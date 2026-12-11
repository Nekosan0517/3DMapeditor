#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelBlockMeshBuilder.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelFaceTable.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Core3D {
namespace VoxelBlockMeshBuilder {

namespace {

constexpr size_t kMaxVerticesPerMesh = 60000;
constexpr uint32_t kCellOccupiedBit = 0x80000000u;
constexpr uint32_t kCellEmissiveBit = 0x40000000u;
constexpr size_t kMaxLocalLightClusters = 8;
constexpr uint64_t kMaxDenseGridCells = 4194304ULL; // 16 MB dense LUT threshold; larger grids use sparse path

struct SubGridDims {
    int dim[3]{ 16, 16, 16 };
    float half[3]{ 0.5f, 0.5f, 0.5f };
    float step = 1.0f / 16.0f;
    bool isUnit = true;

    bool InBounds(int x, int y, int z) const noexcept {
        return x >= 0 && x < dim[0] && y >= 0 && y < dim[1] && z >= 0 && z < dim[2];
    }

    size_t DenseIndex(int x, int y, int z) const noexcept {
        return (static_cast<size_t>(y) * static_cast<size_t>(dim[2]) + static_cast<size_t>(z)) *
            static_cast<size_t>(dim[0]) + static_cast<size_t>(x);
    }
};

struct CellLookup {
    const SubGridDims* dims = nullptr;
    const std::vector<uint32_t>* dense = nullptr;
    const std::unordered_map<VoxelCoord, uint32_t, VoxelCoordHash>* sparse = nullptr;

    uint32_t Get(int x, int y, int z) const noexcept {
        if (!dims->InBounds(x, y, z)) return 0u;
        if (dense) return (*dense)[dims->DenseIndex(x, y, z)];
        auto it = sparse->find(VoxelCoord{ x, y, z });
        return (it != sparse->end()) ? it->second : 0u;
    }
};

uint32_t PackCellKey(const ColorRGB& c, bool emissive) noexcept {
    return kCellOccupiedBit | (emissive ? kCellEmissiveBit : 0u) |
        (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
}

bool IsEmissiveKey(uint32_t k) noexcept { return (k & kCellEmissiveBit) != 0; }

ColorRGB UnpackColorKey(uint32_t k) noexcept {
    return ColorRGB{
        static_cast<uint8_t>((k >> 16) & 0xFFu),
        static_cast<uint8_t>((k >> 8) & 0xFFu),
        static_cast<uint8_t>(k & 0xFFu)
    };
}

void AppendQuadToGroup(
    std::vector<MeshData3D>& groupMeshes, int8_t faceGroup,
    const std::array<VECTOR, 4>& positions, const VECTOR& normal,
    const ColorRGB& color, size_t& totalTriangles) {

    if (groupMeshes.empty() || groupMeshes.back().vertices.size() + 4 > kMaxVerticesPerMesh) {
        MeshData3D nextMesh;
        nextMesh.faceGroup = faceGroup;
        groupMeshes.push_back(std::move(nextMesh));
    }
    MeshData3D& dst = groupMeshes.back();
    const unsigned short base = static_cast<unsigned short>(dst.vertices.size());
    const COLOR_U8 dif = GetColorU8(color.r, color.g, color.b, 255);
    const COLOR_U8 spc = GetColorU8(30, 30, 30, 255);
    for (const auto& pos : positions) dst.vertices.push_back(MakeVertex3D(pos, normal, dif, spc));
    for (unsigned short qi : kVoxelQuadIndices) dst.indices.push_back(static_cast<unsigned short>(base + qi));
    totalTriangles += 2;
}

void EmitGreedySliceQuads(
    std::vector<uint32_t>& mask, int dimU, int dimV, const SubGridDims& g,
    const VoxelFaceSpec& face, int slice, int8_t groupTag,
    std::vector<MeshData3D>& litTargetGroup, std::vector<MeshData3D>& emissiveTargetGroup,
    size_t& totalTriangles) {

    const size_t strideU = static_cast<size_t>(dimU);
    const VECTOR normal = face.Normal();

    for (int v = 0; v < dimV; ++v) {
        for (int u = 0; u < dimU; ) {
            const uint32_t cKey = mask[static_cast<size_t>(v) * strideU + static_cast<size_t>(u)];
            if (cKey == 0) { ++u; continue; }

            int w = 1;
            while (u + w < dimU && mask[static_cast<size_t>(v) * strideU + static_cast<size_t>(u + w)] == cKey) ++w;

            int h = 1;
            while (v + h < dimV) {
                bool match = true;
                const size_t rowBase = static_cast<size_t>(v + h) * strideU;
                for (int k = 0; k < w; ++k) {
                    if (mask[rowBase + static_cast<size_t>(u + k)] != cKey) { match = false; break; }
                }
                if (!match) break;
                ++h;
            }

            for (int dv = 0; dv < h; ++dv) {
                const size_t rowBase = static_cast<size_t>(v + dv) * strideU;
                for (int du = 0; du < w; ++du) mask[rowBase + static_cast<size_t>(u + du)] = 0;
            }

            float bounds[3][2]{};
            bounds[face.axis][0] = static_cast<float>(slice) * g.step - g.half[face.axis];
            bounds[face.axis][1] = static_cast<float>(slice + 1) * g.step - g.half[face.axis];
            bounds[face.uAxis][0] = static_cast<float>(u) * g.step - g.half[face.uAxis];
            bounds[face.uAxis][1] = static_cast<float>(u + w) * g.step - g.half[face.uAxis];
            bounds[face.vAxis][0] = static_cast<float>(v) * g.step - g.half[face.vAxis];
            bounds[face.vAxis][1] = static_cast<float>(v + h) * g.step - g.half[face.vAxis];

            std::array<VECTOR, 4> quadPos{};
            for (size_t c = 0; c < 4; ++c) {
                quadPos[c] = VGet(bounds[0][face.corners[c][0]], bounds[1][face.corners[c][1]], bounds[2][face.corners[c][2]]);
            }
            auto& dstGroup = IsEmissiveKey(cKey) ? emissiveTargetGroup : litTargetGroup;
            AppendQuadToGroup(dstGroup, groupTag, quadPos, normal, UnpackColorKey(cKey), totalTriangles);
            u += w;
        }
    }
}

void BuildMergedFullMeshes(const std::vector<MeshData3D>& srcMeshes, std::vector<MeshData3D>& dstFullMeshes) {
    if (srcMeshes.size() <= 1) return;
    MeshData3D current;
    auto flushCurrent = [&]() {
        if (!current.vertices.empty() && current.indices.size() >= 3) {
            dstFullMeshes.push_back(std::move(current));
            current = MeshData3D{};
        }
    };
    for (const auto& src : srcMeshes) {
        if (src.vertices.empty() || src.indices.size() < 3) continue;
        if (current.vertices.size() + src.vertices.size() > kMaxVerticesPerMesh && !current.vertices.empty()) {
            flushCurrent();
        }
        const unsigned short base = static_cast<unsigned short>(current.vertices.size());
        current.vertices.insert(current.vertices.end(), src.vertices.begin(), src.vertices.end());
        current.indices.reserve(current.indices.size() + src.indices.size());
        for (unsigned short idx : src.indices) current.indices.push_back(static_cast<unsigned short>(base + idx));
    }
    flushCurrent();
}

void ExtractLocalLights(
    const std::vector<VoxelCoord>& emissiveCoords,
    const CellLookup& lookup,
    std::vector<LocalLightEmitter>& outLights) {

    const SubGridDims& g = *lookup.dims;
    std::unordered_set<VoxelCoord, VoxelCoordHash> visited;
    visited.reserve(emissiveCoords.size());
    std::vector<VoxelCoord> queue;

    struct ClusterInfo {
        LocalLightEmitter emitter;
        size_t cellCount = 0;
    };
    std::vector<ClusterInfo> clusters;
    static constexpr int kDirs[6][3] = {
        { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }
    };

    for (const VoxelCoord& start : emissiveCoords) {
        if (!visited.insert(start).second) continue;
        queue.clear();
        queue.push_back(start);

        double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
        uint64_t sumR = 0, sumG = 0, sumB = 0;
        for (size_t head = 0; head < queue.size(); ++head) {
            const VoxelCoord cur = queue[head];
            const ColorRGB col = UnpackColorKey(lookup.Get(cur.x, cur.y, cur.z));
            sumX += static_cast<double>(cur.x) + 0.5;
            sumY += static_cast<double>(cur.y) + 0.5;
            sumZ += static_cast<double>(cur.z) + 0.5;
            sumR += col.r; sumG += col.g; sumB += col.b;

            for (const auto& d : kDirs) {
                const VoxelCoord nc{ cur.x + d[0], cur.y + d[1], cur.z + d[2] };
                if (IsEmissiveKey(lookup.Get(nc.x, nc.y, nc.z)) && visited.insert(nc).second) {
                    queue.push_back(nc);
                }
            }
        }

        const size_t count = queue.size();
        const double inv = 1.0 / static_cast<double>(count);
        ClusterInfo info;
        info.cellCount = count;
        info.emitter.localPos = VGet(
            static_cast<float>(sumX * inv) * g.step - g.half[0],
            static_cast<float>(sumY * inv) * g.step - g.half[1],
            static_cast<float>(sumZ * inv) * g.step - g.half[2]);
        info.emitter.color = ColorRGB{
            static_cast<uint8_t>(sumR / count),
            static_cast<uint8_t>(sumG / count),
            static_cast<uint8_t>(sumB / count)
        };
        info.emitter.intensityScale = std::clamp(0.85f + 0.12f * std::log2(static_cast<float>(count) + 1.0f), 0.85f, 1.35f);
        clusters.push_back(info);
    }

    if (clusters.size() > kMaxLocalLightClusters) {
        std::partial_sort(clusters.begin(), clusters.begin() + static_cast<std::ptrdiff_t>(kMaxLocalLightClusters),
            clusters.end(), [](const ClusterInfo& a, const ClusterInfo& b) { return a.cellCount > b.cellCount; });
        clusters.resize(kMaxLocalLightClusters);
    }
    outLights.reserve(clusters.size());
    for (const auto& c : clusters) outLights.push_back(c.emitter);
}

} // namespace

ModelData3D Build(const VoxelBlockAsset& asset) {
    ModelData3D model;
    const int res = std::clamp(asset.resolution, VoxelBlockAssetIO::kMinResolution, VoxelBlockAssetIO::kMaxResolution);
    const BlockFootprint fp = asset.footprint.Sanitized();
    model.isVoxelFacePartitioned = fp.IsUnit();
    if (asset.voxels.empty()) return model;

    SubGridDims g;
    g.dim[0] = res * static_cast<int>(fp.x);
    g.dim[1] = res * static_cast<int>(fp.y);
    g.dim[2] = res * static_cast<int>(fp.z);
    g.half[0] = static_cast<float>(fp.x) * 0.5f;
    g.half[1] = static_cast<float>(fp.y) * 0.5f;
    g.half[2] = static_cast<float>(fp.z) * 0.5f;
    g.step = 1.0f / static_cast<float>(res);
    g.isUnit = fp.IsUnit();

    const uint64_t totalCells = static_cast<uint64_t>(g.dim[0]) * static_cast<uint64_t>(g.dim[1]) * static_cast<uint64_t>(g.dim[2]);
    const bool useDense = (totalCells <= kMaxDenseGridCells);

    std::vector<uint32_t> denseKeys;
    std::unordered_map<VoxelCoord, uint32_t, VoxelCoordHash> sparseKeys;
    std::vector<VoxelCoord> emissiveCoords;
    if (useDense) denseKeys.assign(static_cast<size_t>(totalCells), 0u);
    else sparseKeys.reserve(asset.voxels.size());

    for (const auto& cell : asset.voxels) {
        if (!g.InBounds(cell.coord.x, cell.coord.y, cell.coord.z)) continue;
        const uint32_t key = PackCellKey(cell.color, cell.emissive);
        if (useDense) denseKeys[g.DenseIndex(cell.coord.x, cell.coord.y, cell.coord.z)] = key;
        else sparseKeys[cell.coord] = key;
        if (cell.emissive) emissiveCoords.push_back(cell.coord);
    }

    const CellLookup lookup{ &g, useDense ? &denseKeys : nullptr, useDense ? nullptr : &sparseKeys };
    std::array<std::vector<MeshData3D>, 6> outerLitGroups, outerEmissiveGroups;
    std::vector<MeshData3D> innerLitGroup, innerEmissiveGroup;
    std::vector<uint32_t> mask;

    for (int d = 0; d < 6; ++d) {
        const auto& face = kVoxelFaces[static_cast<size_t>(d)];
        const int dimAxis = g.dim[face.axis];
        const int dimU = g.dim[face.uAxis];
        const int dimV = g.dim[face.vAxis];
        const size_t sliceCells = static_cast<size_t>(dimU) * static_cast<size_t>(dimV);
        const int outerSlice = ((face.dx + face.dy + face.dz) > 0) ? (dimAxis - 1) : 0;

        if (useDense) {
            mask.assign(sliceCells, 0u);
            for (int s = 0; s < dimAxis; ++s) {
                std::fill(mask.begin(), mask.end(), 0u);
                size_t visibleCount = 0;
                for (int v = 0; v < dimV; ++v) {
                    for (int u = 0; u < dimU; ++u) {
                        int p[3]{};
                        p[face.axis] = s; p[face.uAxis] = u; p[face.vAxis] = v;
                        const uint32_t key = denseKeys[g.DenseIndex(p[0], p[1], p[2])];
                        if (key == 0u) continue;
                        const int nx = p[0] + face.dx, ny = p[1] + face.dy, nz = p[2] + face.dz;
                        if (g.InBounds(nx, ny, nz) && denseKeys[g.DenseIndex(nx, ny, nz)] != 0u) continue;
                        mask[static_cast<size_t>(v) * static_cast<size_t>(dimU) + static_cast<size_t>(u)] = key;
                        ++visibleCount;
                    }
                }
                if (visibleCount == 0) continue;
                const bool isOuter = g.isUnit && (s == outerSlice);
                if (isOuter && visibleCount == sliceCells) model.opaqueFaceMask |= static_cast<uint8_t>(1u << d);
                auto& litGrp = isOuter ? outerLitGroups[static_cast<size_t>(d)] : innerLitGroup;
                auto& emGrp = isOuter ? outerEmissiveGroups[static_cast<size_t>(d)] : innerEmissiveGroup;
                EmitGreedySliceQuads(mask, dimU, dimV, g, face, s, isOuter ? static_cast<int8_t>(d) : static_cast<int8_t>(-1),
                    litGrp, emGrp, model.totalTriangles);
            }
        }
        else {
            // Sparse path for arbitrarily huge multi-block / high-res assets: only visit populated slices.
            std::unordered_map<int, std::vector<std::tuple<int, int, uint32_t>>> bySlice;
            for (const auto& [coord, key] : sparseKeys) {
                if (lookup.Get(coord.x + face.dx, coord.y + face.dy, coord.z + face.dz) != 0u) continue;
                const int p[3] = { coord.x, coord.y, coord.z };
                bySlice[p[face.axis]].emplace_back(p[face.uAxis], p[face.vAxis], key);
            }
            mask.assign(sliceCells, 0u);
            for (const auto& [s, entries] : bySlice) {
                for (const auto& [u, v, key] : entries) {
                    mask[static_cast<size_t>(v) * static_cast<size_t>(dimU) + static_cast<size_t>(u)] = key;
                }
                EmitGreedySliceQuads(mask, dimU, dimV, g, face, s, -1, innerLitGroup, innerEmissiveGroup, model.totalTriangles);
            }
        }
    }

    for (auto& m : innerLitGroup) model.meshes.push_back(std::move(m));
    for (int d = 0; d < 6; ++d) for (auto& m : outerLitGroups[static_cast<size_t>(d)]) model.meshes.push_back(std::move(m));
    for (auto& m : innerEmissiveGroup) model.emissiveMeshes.push_back(std::move(m));
    for (int d = 0; d < 6; ++d) for (auto& m : outerEmissiveGroups[static_cast<size_t>(d)]) model.emissiveMeshes.push_back(std::move(m));

    BuildMergedFullMeshes(model.meshes, model.fullMeshes);
    BuildMergedFullMeshes(model.emissiveMeshes, model.emissiveFullMeshes);

    if (!emissiveCoords.empty()) {
        ExtractLocalLights(emissiveCoords, lookup, model.localLights);
    }
    return model;
}

} // namespace VoxelBlockMeshBuilder
} // namespace Core3D
