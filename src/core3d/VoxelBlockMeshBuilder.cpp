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

struct FaceQuadSpec {
    int dx, dy, dz;
    VECTOR normal;
    std::array<std::array<int, 3>, 4> corners; // 0 -> min, 1 -> max (DxLib LH clockwise from outside)
};

const std::array<FaceQuadSpec, 6>& GetFaceSpecs() {
    static const std::array<FaceQuadSpec, 6> kFaces = {{
        // -Z
        { 0, 0, -1, VGet(0.0f, 0.0f, -1.0f), {{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }} },
        // +Z
        { 0, 0,  1, VGet(0.0f, 0.0f,  1.0f), {{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} }} },
        // -X
        { -1, 0, 0, VGet(-1.0f, 0.0f, 0.0f), {{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} }} },
        // +X
        {  1, 0, 0, VGet( 1.0f, 0.0f, 0.0f), {{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} }} },
        // +Y
        { 0,  1, 0, VGet(0.0f,  1.0f, 0.0f), {{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} }} },
        // -Y
        { 0, -1, 0, VGet(0.0f, -1.0f, 0.0f), {{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} }} },
    }};
    return kFaces;
}

size_t GridIndex(int x, int y, int z, int resolution) {
    return (static_cast<size_t>(y) * static_cast<size_t>(resolution) + static_cast<size_t>(z)) *
               static_cast<size_t>(resolution) +
           static_cast<size_t>(x);
}

void AppendQuad(
    ModelData3D& model,
    MeshData3D*& currentMesh,
    const std::array<VECTOR, 4>& positions,
    const VECTOR& normal,
    const ColorRGB& color) {

    constexpr size_t kMaxVerticesPerMesh = 60000;
    if (!currentMesh || currentMesh->vertices.size() + 4 > kMaxVerticesPerMesh) {
        MeshData3D nextMesh;
        nextMesh.name = "voxel_mesh_" + std::to_string(model.meshes.size());
        model.meshes.push_back(std::move(nextMesh));
        currentMesh = &model.meshes.back();
    }

    const unsigned short base = static_cast<unsigned short>(currentMesh->vertices.size());
    const COLOR_U8 dif = GetColorU8(color.r, color.g, color.b, 255);
    const COLOR_U8 spc = GetColorU8(30, 30, 30, 255);

    for (const auto& pos : positions) {
        VERTEX3D v{};
        v.pos = pos;
        v.norm = normal;
        v.dif = dif;
        v.spc = spc;
        currentMesh->vertices.push_back(v);
    }

    currentMesh->indices.push_back(base + 0);
    currentMesh->indices.push_back(base + 1);
    currentMesh->indices.push_back(base + 2);
    currentMesh->indices.push_back(base + 0);
    currentMesh->indices.push_back(base + 2);
    currentMesh->indices.push_back(base + 3);

    model.totalVertices += 4;
    model.totalTriangles += 2;
}

} // namespace

ModelData3D Build(const VoxelBlockAsset& asset, const std::string& sourceKey) {
    ModelData3D model;
    model.sourcePath = sourceKey;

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
    std::vector<ColorRGB> colors(gridVolume);

    for (const auto& cell : asset.voxels) {
        if (cell.coord.x < 0 || cell.coord.x >= res ||
            cell.coord.y < 0 || cell.coord.y >= res ||
            cell.coord.z < 0 || cell.coord.z >= res) {
            continue;
        }
        const size_t idx = GridIndex(cell.coord.x, cell.coord.y, cell.coord.z, res);
        occupied[idx] = 1;
        colors[idx] = cell.color;
    }

    const float step = 1.0f / static_cast<float>(res);
    const auto& faces = GetFaceSpecs();
    MeshData3D* currentMesh = nullptr;

    for (int y = 0; y < res; ++y) {
        for (int z = 0; z < res; ++z) {
            for (int x = 0; x < res; ++x) {
                const size_t idx = GridIndex(x, y, z, res);
                if (!occupied[idx]) {
                    continue;
                }

                const float xs[2] = { static_cast<float>(x) * step - 0.5f, static_cast<float>(x + 1) * step - 0.5f };
                const float ys[2] = { static_cast<float>(y) * step - 0.5f, static_cast<float>(y + 1) * step - 0.5f };
                const float zs[2] = { static_cast<float>(z) * step - 0.5f, static_cast<float>(z + 1) * step - 0.5f };
                const ColorRGB& color = colors[idx];

                for (const auto& face : faces) {
                    const int nx = x + face.dx;
                    const int ny = y + face.dy;
                    const int nz = z + face.dz;
                    if (nx >= 0 && nx < res && ny >= 0 && ny < res && nz >= 0 && nz < res) {
                        if (occupied[GridIndex(nx, ny, nz, res)]) {
                            continue;
                        }
                    }

                    std::array<VECTOR, 4> quadPos{};
                    for (size_t c = 0; c < 4; ++c) {
                        quadPos[c] = VGet(
                            xs[face.corners[c][0]],
                            ys[face.corners[c][1]],
                            zs[face.corners[c][2]]);
                    }
                    AppendQuad(model, currentMesh, quadPos, face.normal, color);
                }
            }
        }
    }

    return model;
}

} // namespace VoxelBlockMeshBuilder
} // namespace Core3D
