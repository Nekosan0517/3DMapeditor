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
#include <vector>

namespace Core3D {
namespace VoxelBlockMeshBuilder {

namespace {

constexpr size_t kMaxVerticesPerMesh = 60000;
constexpr uint32_t kCellOccupiedBit = 0x80000000u;
constexpr uint32_t kCellEmissiveBit = 0x40000000u;
constexpr size_t kMaxLocalLightClusters = 8;

size_t GridIndex(int x, int y, int z, int res) {
    const size_t r = static_cast<size_t>(res);
    return (static_cast<size_t>(y) * r + static_cast<size_t>(z)) * r + static_cast<size_t>(x);
}

uint32_t PackCellKey(const ColorRGB& c, bool emissive) {
    return kCellOccupiedBit | (emissive ? kCellEmissiveBit : 0u) |
        (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
}

bool IsEmissiveKey(uint32_t k) noexcept {
    return (k & kCellEmissiveBit) != 0;
}

ColorRGB UnpackColorKey(uint32_t k) {
    return ColorRGB{ static_cast<uint8_t>((k >> 16) & 0xFFu), static_cast<uint8_t>((k >> 8) & 0xFFu), static_cast<uint8_t>(k & 0xFFu) };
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
    for (const auto& pos : positions) {
        dst.vertices.push_back(MakeVertex3D(pos, normal, dif, spc));
    }
    for (unsigned short qi : kVoxelQuadIndices) {
        dst.indices.push_back(static_cast<unsigned short>(base + qi));
    }
    totalTriangles += 2;
}

size_t BuildSliceMask(
    const std::vector<uint8_t>& occupied, const std::vector<uint32_t>& colorKeys,
    int res, const VoxelFaceSpec& face, int slice, std::vector<uint32_t>& outMask) {

    std::fill(outMask.begin(), outMask.end(), 0);
    size_t visibleCount = 0;
    const size_t r = static_cast<size_t>(res);

    for (int v = 0; v < res; ++v) {
        for (int u = 0; u < res; ++u) {
            int p[3]{};
            p[face.axis] = slice;
            p[face.uAxis] = u;
            p[face.vAxis] = v;

            const size_t ci = GridIndex(p[0], p[1], p[2], res);
            if (!occupied[ci]) continue;

            const int nx = p[0] + face.dx, ny = p[1] + face.dy, nz = p[2] + face.dz;
            if (nx >= 0 && nx < res && ny >= 0 && ny < res && nz >= 0 && nz < res &&
                occupied[GridIndex(nx, ny, nz, res)]) {
                continue;
            }
            outMask[static_cast<size_t>(v) * r + static_cast<size_t>(u)] = colorKeys[ci];
            ++visibleCount;
        }
    }
    return visibleCount;
}

void EmitGreedySliceQuads(
    std::vector<uint32_t>& mask, int res, float step,
    const VoxelFaceSpec& face, int slice, int8_t groupTag,
    std::vector<MeshData3D>& litTargetGroup,
    std::vector<MeshData3D>& emissiveTargetGroup,
    size_t& totalTriangles) {

    const size_t r = static_cast<size_t>(res);
    const VECTOR normal = face.Normal();

    for (int v = 0; v < res; ++v) {
        for (int u = 0; u < res; ) {
            const uint32_t cKey = mask[static_cast<size_t>(v) * r + static_cast<size_t>(u)];
            if (cKey == 0) { ++u; continue; }

            int w = 1;
            while (u + w < res && mask[static_cast<size_t>(v) * r + static_cast<size_t>(u + w)] == cKey) ++w;

            int h = 1;
            while (v + h < res) {
                bool match = true;
                const size_t rowBase = static_cast<size_t>(v + h) * r;
                for (int k = 0; k < w; ++k) {
                    if (mask[rowBase + static_cast<size_t>(u + k)] != cKey) { match = false; break; }
                }
                if (!match) break;
                ++h;
            }

            for (int dv = 0; dv < h; ++dv) {
                const size_t rowBase = static_cast<size_t>(v + dv) * r;
                for (int du = 0; du < w; ++du) mask[rowBase + static_cast<size_t>(u + du)] = 0;
            }

            float bounds[3][2]{};
            bounds[face.axis][0] = static_cast<float>(slice) * step - 0.5f;
            bounds[face.axis][1] = static_cast<float>(slice + 1) * step - 0.5f;
            bounds[face.uAxis][0] = static_cast<float>(u) * step - 0.5f;
            bounds[face.uAxis][1] = static_cast<float>(u + w) * step - 0.5f;
            bounds[face.vAxis][0] = static_cast<float>(v) * step - 0.5f;
            bounds[face.vAxis][1] = static_cast<float>(v + h) * step - 0.5f;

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
        for (unsigned short idx : src.indices) {
            current.indices.push_back(static_cast<unsigned short>(base + idx));
        }
    }
    flushCurrent();
}

void ExtractLocalLights(
    const std::vector<uint32_t>& colorKeys,
    int res,
    float step,
    std::vector<LocalLightEmitter>& outLights) {

    const size_t totalCells = colorKeys.size();
    std::vector<uint8_t> visited(totalCells, 0);
    std::vector<VoxelCoord> queue;

    struct ClusterInfo {
        LocalLightEmitter emitter;
        size_t cellCount = 0;
    };
    std::vector<ClusterInfo> clusters;

    static constexpr int kDirs[6][3] = {
        { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }
    };

    for (int y = 0; y < res; ++y) {
        for (int z = 0; z < res; ++z) {
            for (int x = 0; x < res; ++x) {
                const size_t startIdx = GridIndex(x, y, z, res);
                if (visited[startIdx] || !IsEmissiveKey(colorKeys[startIdx])) continue;

                queue.clear();
                queue.push_back({ x, y, z });
                visited[startIdx] = 1;

                double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
                uint64_t sumR = 0, sumG = 0, sumB = 0;

                for (size_t head = 0; head < queue.size(); ++head) {
                    const VoxelCoord cur = queue[head];
                    const ColorRGB col = UnpackColorKey(colorKeys[GridIndex(cur.x, cur.y, cur.z, res)]);
                    sumX += static_cast<double>(cur.x) + 0.5;
                    sumY += static_cast<double>(cur.y) + 0.5;
                    sumZ += static_cast<double>(cur.z) + 0.5;
                    sumR += col.r;
                    sumG += col.g;
                    sumB += col.b;

                    for (const auto& d : kDirs) {
                        const int nx = cur.x + d[0], ny = cur.y + d[1], nz = cur.z + d[2];
                        if (nx < 0 || nx >= res || ny < 0 || ny >= res || nz < 0 || nz >= res) continue;
                        const size_t nIdx = GridIndex(nx, ny, nz, res);
                        if (!visited[nIdx] && IsEmissiveKey(colorKeys[nIdx])) {
                            visited[nIdx] = 1;
                            queue.push_back({ nx, ny, nz });
                        }
                    }
                }

                const size_t count = queue.size();
                const double invCount = 1.0 / static_cast<double>(count);
                ClusterInfo info;
                info.cellCount = count;
                info.emitter.localPos = VGet(
                    static_cast<float>(sumX * invCount) * step - 0.5f,
                    static_cast<float>(sumY * invCount) * step - 0.5f,
                    static_cast<float>(sumZ * invCount) * step - 0.5f);
                info.emitter.color = ColorRGB{
                    static_cast<uint8_t>(sumR / count),
                    static_cast<uint8_t>(sumG / count),
                    static_cast<uint8_t>(sumB / count)
                };
                // Single sub-voxel still emits clearly; larger clusters scale gently up to 1.35x.
                info.emitter.intensityScale = std::clamp(0.85f + 0.12f * std::log2(static_cast<float>(count) + 1.0f), 0.85f, 1.35f);
                clusters.push_back(info);
            }
        }
    }

    if (clusters.size() > kMaxLocalLightClusters) {
        std::partial_sort(
            clusters.begin(),
            clusters.begin() + static_cast<std::ptrdiff_t>(kMaxLocalLightClusters),
            clusters.end(),
            [](const ClusterInfo& a, const ClusterInfo& b) { return a.cellCount > b.cellCount; });
        clusters.resize(kMaxLocalLightClusters);
    }

    outLights.reserve(clusters.size());
    for (const auto& c : clusters) {
        outLights.push_back(c.emitter);
    }
}

} // namespace

ModelData3D Build(const VoxelBlockAsset& asset) {
    ModelData3D model;
    model.isVoxelFacePartitioned = true;

    const int res = std::clamp(asset.resolution, VoxelBlockAssetIO::kMinResolution, VoxelBlockAssetIO::kMaxResolution);
    if (asset.voxels.empty()) return model;

    const size_t r = static_cast<size_t>(res);
    std::vector<uint8_t> occupied(r * r * r, 0);
    std::vector<uint32_t> colorKeys(r * r * r, 0);
    bool hasAnyEmissiveCell = false;

    for (const auto& cell : asset.voxels) {
        if (cell.coord.x < 0 || cell.coord.x >= res || cell.coord.y < 0 || cell.coord.y >= res || cell.coord.z < 0 || cell.coord.z >= res) {
            continue;
        }
        const size_t idx = GridIndex(cell.coord.x, cell.coord.y, cell.coord.z, res);
        occupied[idx] = 1;
        colorKeys[idx] = PackCellKey(cell.color, cell.emissive);
        if (cell.emissive) hasAnyEmissiveCell = true;
    }

    const float step = 1.0f / static_cast<float>(res);
    const size_t sliceCells = r * r;
    std::vector<uint32_t> mask(sliceCells, 0);
    std::array<std::vector<MeshData3D>, 6> outerLitGroups;
    std::array<std::vector<MeshData3D>, 6> outerEmissiveGroups;
    std::vector<MeshData3D> innerLitGroup;
    std::vector<MeshData3D> innerEmissiveGroup;

    for (int d = 0; d < 6; ++d) {
        const auto& face = kVoxelFaces[static_cast<size_t>(d)];
        const int outerSlice = ((face.dx + face.dy + face.dz) > 0) ? (res - 1) : 0;

        for (int s = 0; s < res; ++s) {
            const bool isOuterSlice = (s == outerSlice);
            const size_t visibleCount = BuildSliceMask(occupied, colorKeys, res, face, s, mask);
            if (visibleCount == 0) continue;
            if (isOuterSlice && visibleCount == sliceCells) {
                model.opaqueFaceMask |= static_cast<uint8_t>(1u << d);
            }
            auto& litGroup = isOuterSlice ? outerLitGroups[static_cast<size_t>(d)] : innerLitGroup;
            auto& emGroup = isOuterSlice ? outerEmissiveGroups[static_cast<size_t>(d)] : innerEmissiveGroup;
            EmitGreedySliceQuads(
                mask, res, step, face, s,
                isOuterSlice ? static_cast<int8_t>(d) : static_cast<int8_t>(-1),
                litGroup, emGroup, model.totalTriangles);
        }
    }

    for (auto& m : innerLitGroup) model.meshes.push_back(std::move(m));
    for (int d = 0; d < 6; ++d) {
        for (auto& m : outerLitGroups[static_cast<size_t>(d)]) model.meshes.push_back(std::move(m));
    }
    for (auto& m : innerEmissiveGroup) model.emissiveMeshes.push_back(std::move(m));
    for (int d = 0; d < 6; ++d) {
        for (auto& m : outerEmissiveGroups[static_cast<size_t>(d)]) model.emissiveMeshes.push_back(std::move(m));
    }

    BuildMergedFullMeshes(model.meshes, model.fullMeshes);
    BuildMergedFullMeshes(model.emissiveMeshes, model.emissiveFullMeshes);

    if (hasAnyEmissiveCell) {
        ExtractLocalLights(colorKeys, res, step, model.localLights);
    }
    return model;
}

} // namespace VoxelBlockMeshBuilder
} // namespace Core3D
