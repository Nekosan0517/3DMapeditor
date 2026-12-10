#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelBlockMeshBuilder.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelFaceTable.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace Core3D {
namespace VoxelBlockMeshBuilder {

namespace {

constexpr size_t kMaxVerticesPerMesh = 60000;

size_t GridIndex(int x, int y, int z, int res) {
    const size_t r = static_cast<size_t>(res);
    return (static_cast<size_t>(y) * r + static_cast<size_t>(z)) * r + static_cast<size_t>(x);
}

uint32_t PackColorKey(const ColorRGB& c) {
    return 0xFF000000u | (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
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
    std::vector<MeshData3D>& targetGroup, size_t& totalTriangles) {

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
            AppendQuadToGroup(targetGroup, groupTag, quadPos, normal, UnpackColorKey(cKey), totalTriangles);
            u += w;
        }
    }
}

void BuildMergedFullMeshes(ModelData3D& model) {
    if (model.meshes.size() <= 1) return;

    MeshData3D current;
    auto flushCurrent = [&]() {
        if (!current.vertices.empty() && current.indices.size() >= 3) {
            model.fullMeshes.push_back(std::move(current));
            current = MeshData3D{};
        }
    };

    for (const auto& src : model.meshes) {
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

} // namespace

ModelData3D Build(const VoxelBlockAsset& asset) {
    ModelData3D model;
    model.isVoxelFacePartitioned = true;

    const int res = std::clamp(asset.resolution, VoxelBlockAssetIO::kMinResolution, VoxelBlockAssetIO::kMaxResolution);
    if (asset.voxels.empty()) return model;

    const size_t r = static_cast<size_t>(res);
    std::vector<uint8_t> occupied(r * r * r, 0);
    std::vector<uint32_t> colorKeys(r * r * r, 0);

    for (const auto& cell : asset.voxels) {
        if (cell.coord.x < 0 || cell.coord.x >= res || cell.coord.y < 0 || cell.coord.y >= res || cell.coord.z < 0 || cell.coord.z >= res) {
            continue;
        }
        const size_t idx = GridIndex(cell.coord.x, cell.coord.y, cell.coord.z, res);
        occupied[idx] = 1;
        colorKeys[idx] = PackColorKey(cell.color);
    }

    const float step = 1.0f / static_cast<float>(res);
    const size_t sliceCells = r * r;
    std::vector<uint32_t> mask(sliceCells, 0);
    std::array<std::vector<MeshData3D>, 6> outerGroups;
    std::vector<MeshData3D> innerGroup;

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
            auto& targetGroup = isOuterSlice ? outerGroups[static_cast<size_t>(d)] : innerGroup;
            EmitGreedySliceQuads(mask, res, step, face, s, isOuterSlice ? static_cast<int8_t>(d) : static_cast<int8_t>(-1), targetGroup, model.totalTriangles);
        }
    }

    for (auto& m : innerGroup) model.meshes.push_back(std::move(m));
    for (int d = 0; d < 6; ++d) {
        for (auto& m : outerGroups[static_cast<size_t>(d)]) model.meshes.push_back(std::move(m));
    }

    BuildMergedFullMeshes(model);
    return model;
}

} // namespace VoxelBlockMeshBuilder
} // namespace Core3D
