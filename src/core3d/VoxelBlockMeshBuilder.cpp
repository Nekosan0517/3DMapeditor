#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelBlockMeshBuilder.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace Core3D {
namespace VoxelBlockMeshBuilder {

namespace {

constexpr size_t kMaxVerticesPerMesh = 60000;

struct FaceQuadSpec {
    int dx, dy, dz;
    int axis;  // 0=X, 1=Y, 2=Z
    int uAxis;
    int vAxis;
    VECTOR normal;
    std::array<std::array<int, 3>, 4> corners; // 0 -> min, 1 -> max (DxLib LH clockwise from outside)
};

const std::array<FaceQuadSpec, 6>& GetFaceSpecs() {
    static const std::array<FaceQuadSpec, 6> kFaces = {{
        // 0: -Z
        {  0,  0, -1, 2, 0, 1, VGet( 0.0f,  0.0f, -1.0f), {{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }} },
        // 1: +Z
        {  0,  0,  1, 2, 0, 1, VGet( 0.0f,  0.0f,  1.0f), {{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} }} },
        // 2: -X
        { -1,  0,  0, 0, 2, 1, VGet(-1.0f,  0.0f,  0.0f), {{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} }} },
        // 3: +X
        {  1,  0,  0, 0, 2, 1, VGet( 1.0f,  0.0f,  0.0f), {{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} }} },
        // 4: +Y
        {  0,  1,  0, 1, 0, 2, VGet( 0.0f,  1.0f,  0.0f), {{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} }} },
        // 5: -Y
        {  0, -1,  0, 1, 0, 2, VGet( 0.0f, -1.0f,  0.0f), {{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} }} },
    }};
    return kFaces;
}

size_t GridIndex(int x, int y, int z, int resolution) {
    return (static_cast<size_t>(y) * static_cast<size_t>(resolution) + static_cast<size_t>(z)) *
               static_cast<size_t>(resolution) +
           static_cast<size_t>(x);
}

uint32_t PackColorKey(const ColorRGB& c) {
    return 0xFF000000u |
           (static_cast<uint32_t>(c.r) << 16) |
           (static_cast<uint32_t>(c.g) << 8) |
           static_cast<uint32_t>(c.b);
}

ColorRGB UnpackColorKey(uint32_t key) {
    return ColorRGB{
        static_cast<uint8_t>((key >> 16) & 0xFFu),
        static_cast<uint8_t>((key >> 8) & 0xFFu),
        static_cast<uint8_t>(key & 0xFFu)
    };
}

void AppendQuadToGroup(
    std::vector<MeshData3D>& groupMeshes,
    int8_t faceGroup,
    const std::array<VECTOR, 4>& positions,
    const VECTOR& normal,
    const ColorRGB& color,
    size_t& totalVertices,
    size_t& totalTriangles) {

    if (groupMeshes.empty() || groupMeshes.back().vertices.size() + 4 > kMaxVerticesPerMesh) {
        MeshData3D nextMesh;
        nextMesh.name = (faceGroup >= 0)
            ? ("voxel_face_" + std::to_string(faceGroup) + "_" + std::to_string(groupMeshes.size()))
            : ("voxel_inner_" + std::to_string(groupMeshes.size()));
        nextMesh.faceGroup = faceGroup;
        groupMeshes.push_back(std::move(nextMesh));
    }

    MeshData3D& dst = groupMeshes.back();
    const unsigned short base = static_cast<unsigned short>(dst.vertices.size());
    const COLOR_U8 dif = GetColorU8(color.r, color.g, color.b, 255);
    const COLOR_U8 spc = GetColorU8(30, 30, 30, 255);

    for (const auto& pos : positions) {
        VERTEX3D v{};
        v.pos = pos;
        v.norm = normal;
        v.dif = dif;
        v.spc = spc;
        dst.vertices.push_back(v);
    }

    dst.indices.push_back(base + 0);
    dst.indices.push_back(base + 1);
    dst.indices.push_back(base + 2);
    dst.indices.push_back(base + 0);
    dst.indices.push_back(base + 2);
    dst.indices.push_back(base + 3);

    totalVertices += 4;
    totalTriangles += 2;
}

void BuildMergedFullMeshes(ModelData3D& model) {
    if (model.meshes.size() <= 1) {
        return;
    }

    MeshData3D current;
    current.name = "voxel_full_0";
    current.faceGroup = -1;

    auto flushCurrent = [&]() {
        if (!current.vertices.empty() && current.indices.size() >= 3) {
            model.fullMeshes.push_back(std::move(current));
            current = MeshData3D{};
            current.name = "voxel_full_" + std::to_string(model.fullMeshes.size());
            current.faceGroup = -1;
        }
    };

    for (const auto& src : model.meshes) {
        if (src.vertices.empty() || src.indices.size() < 3) {
            continue;
        }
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

ModelData3D Build(const VoxelBlockAsset& asset, const std::string& sourceKey) {
    ModelData3D model;
    model.sourcePath = sourceKey;
    model.isVoxelFacePartitioned = true;

    const int res = std::clamp(
        asset.resolution,
        VoxelBlockAssetIO::kMinResolution,
        VoxelBlockAssetIO::kMaxResolution);
    if (asset.voxels.empty()) {
        return model;
    }

    const size_t gridVolume =
        static_cast<size_t>(res) * static_cast<size_t>(res) * static_cast<size_t>(res);
    std::vector<uint8_t> occupied(gridVolume, 0);
    std::vector<uint32_t> colorKeys(gridVolume, 0);

    for (const auto& cell : asset.voxels) {
        if (cell.coord.x < 0 || cell.coord.x >= res ||
            cell.coord.y < 0 || cell.coord.y >= res ||
            cell.coord.z < 0 || cell.coord.z >= res) {
            continue;
        }
        const size_t idx = GridIndex(cell.coord.x, cell.coord.y, cell.coord.z, res);
        occupied[idx] = 1;
        colorKeys[idx] = PackColorKey(cell.color);
    }

    const float step = 1.0f / static_cast<float>(res);
    const auto& faces = GetFaceSpecs();
    const size_t sliceCells = static_cast<size_t>(res) * static_cast<size_t>(res);
    std::vector<uint32_t> mask(sliceCells, 0);

    std::array<std::vector<MeshData3D>, 6> outerGroups;
    std::vector<MeshData3D> innerGroup;

    for (int d = 0; d < 6; ++d) {
        const auto& face = faces[static_cast<size_t>(d)];
        const int outerSlice = ((face.dx + face.dy + face.dz) > 0) ? (res - 1) : 0;

        for (int s = 0; s < res; ++s) {
            std::fill(mask.begin(), mask.end(), 0);
            const bool isOuterSlice = (s == outerSlice);
            size_t outerFilledCount = 0;

            for (int v = 0; v < res; ++v) {
                for (int u = 0; u < res; ++u) {
                    int p[3]{};
                    p[face.axis] = s;
                    p[face.uAxis] = u;
                    p[face.vAxis] = v;

                    const size_t ci = GridIndex(p[0], p[1], p[2], res);
                    if (!occupied[ci]) {
                        continue;
                    }

                    const int nx = p[0] + face.dx;
                    const int ny = p[1] + face.dy;
                    const int nz = p[2] + face.dz;
                    if (nx >= 0 && nx < res && ny >= 0 && ny < res && nz >= 0 && nz < res) {
                        if (occupied[GridIndex(nx, ny, nz, res)]) {
                            continue;
                        }
                    }

                    mask[static_cast<size_t>(v) * static_cast<size_t>(res) + static_cast<size_t>(u)] = colorKeys[ci];
                    if (isOuterSlice) {
                        ++outerFilledCount;
                    }
                }
            }

            if (isOuterSlice && outerFilledCount == sliceCells) {
                model.opaqueFaceMask |= static_cast<uint8_t>(1u << d);
            }

            // 2D greedy rectangle merge across identical adjacent colors on this slice.
            auto& targetGroup = isOuterSlice ? outerGroups[static_cast<size_t>(d)] : innerGroup;
            const int8_t groupTag = isOuterSlice ? static_cast<int8_t>(d) : static_cast<int8_t>(-1);

            for (int v = 0; v < res; ++v) {
                for (int u = 0; u < res; ) {
                    const uint32_t cKey = mask[static_cast<size_t>(v) * static_cast<size_t>(res) + static_cast<size_t>(u)];
                    if (cKey == 0) {
                        ++u;
                        continue;
                    }

                    int w = 1;
                    while (u + w < res &&
                           mask[static_cast<size_t>(v) * static_cast<size_t>(res) + static_cast<size_t>(u + w)] == cKey) {
                        ++w;
                    }

                    int h = 1;
                    while (v + h < res) {
                        bool rowMatches = true;
                        const size_t rowBase = static_cast<size_t>(v + h) * static_cast<size_t>(res);
                        for (int k = 0; k < w; ++k) {
                            if (mask[rowBase + static_cast<size_t>(u + k)] != cKey) {
                                rowMatches = false;
                                break;
                            }
                        }
                        if (!rowMatches) {
                            break;
                        }
                        ++h;
                    }

                    for (int dv = 0; dv < h; ++dv) {
                        const size_t rowBase = static_cast<size_t>(v + dv) * static_cast<size_t>(res);
                        for (int du = 0; du < w; ++du) {
                            mask[rowBase + static_cast<size_t>(u + du)] = 0;
                        }
                    }

                    float bounds[3][2]{};
                    bounds[face.axis][0] = static_cast<float>(s) * step - 0.5f;
                    bounds[face.axis][1] = static_cast<float>(s + 1) * step - 0.5f;
                    bounds[face.uAxis][0] = static_cast<float>(u) * step - 0.5f;
                    bounds[face.uAxis][1] = static_cast<float>(u + w) * step - 0.5f;
                    bounds[face.vAxis][0] = static_cast<float>(v) * step - 0.5f;
                    bounds[face.vAxis][1] = static_cast<float>(v + h) * step - 0.5f;

                    std::array<VECTOR, 4> quadPos{};
                    for (size_t c = 0; c < 4; ++c) {
                        quadPos[c] = VGet(
                            bounds[0][face.corners[c][0]],
                            bounds[1][face.corners[c][1]],
                            bounds[2][face.corners[c][2]]);
                    }
                    AppendQuadToGroup(
                        targetGroup,
                        groupTag,
                        quadPos,
                        face.normal,
                        UnpackColorKey(cKey),
                        model.totalVertices,
                        model.totalTriangles);

                    u += w;
                }
            }
        }
    }

    for (auto& m : innerGroup) {
        model.meshes.push_back(std::move(m));
    }
    for (int d = 0; d < 6; ++d) {
        for (auto& m : outerGroups[static_cast<size_t>(d)]) {
            model.meshes.push_back(std::move(m));
        }
    }

    BuildMergedFullMeshes(model);
    return model;
}

} // namespace VoxelBlockMeshBuilder
} // namespace Core3D
