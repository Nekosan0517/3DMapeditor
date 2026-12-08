#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelChunkMeshBuilder.h"

#include <array>
#include <bit>

namespace Core3D {

namespace {

constexpr size_t kMaxVerticesPerBatch = 60000;

struct CubeFaceSpec {
    int dx, dy, dz;
    VECTOR normal;
    std::array<std::array<int, 3>, 4> corners;
};

const std::array<CubeFaceSpec, 6>& GetCubeFaceSpecs() {
    static const std::array<CubeFaceSpec, 6> kFaces = {{
        { 0, 0, -1, VGet(0.0f, 0.0f, -1.0f), {{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }} },
        { 0, 0,  1, VGet(0.0f, 0.0f,  1.0f), {{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} }} },
        { -1, 0, 0, VGet(-1.0f, 0.0f, 0.0f), {{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} }} },
        {  1, 0, 0, VGet( 1.0f, 0.0f, 0.0f), {{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} }} },
        { 0,  1, 0, VGet(0.0f,  1.0f, 0.0f), {{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} }} },
        { 0, -1, 0, VGet(0.0f, -1.0f, 0.0f), {{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} }} },
    }};
    return kFaces;
}

struct CpuMeshAccumulator {
    std::vector<VERTEX3D> vertices;
    std::vector<unsigned short> indices;

    void FlushTo(std::vector<GpuSubMesh>& dst) {
        if (vertices.empty() || indices.size() < 3) {
            vertices.clear();
            indices.clear();
            return;
        }
        GpuSubMesh sub;
        if (sub.Upload(vertices, indices)) {
            dst.push_back(std::move(sub));
        }
        vertices.clear();
        indices.clear();
    }

    void EnsureCapacity(size_t addVertices, std::vector<GpuSubMesh>& dst) {
        if (vertices.size() + addVertices > kMaxVerticesPerBatch && !vertices.empty()) {
            FlushTo(dst);
        }
    }
};

struct ResolvedBlockVisual {
    bool isOpaqueSolidCube = true;
    ColorRGB solidColor{ 180, 180, 180 };
    std::shared_ptr<const ModelData3D> model;
    bool isUserVoxel = false;
};

ResolvedBlockVisual ResolveBlockVisual(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache) {

    ResolvedBlockVisual vis;
    if (block.useCustomColor) {
        vis.solidColor = block.customColor;
        return vis;
    }

    const BlockDefinition* def = registry.Find(block.blockId);
    const std::string& modelPath = !block.modelPath.empty()
        ? block.modelPath
        : (def ? def->defaultModelPath : std::string{});

    if (!modelPath.empty()) {
        vis.model = modelCache.GetOrLoad(modelPath);
    }

    if (vis.model) {
        vis.isOpaqueSolidCube = false;
        vis.isUserVoxel = (def && def->sourceKind == BlockSourceKind::UserVoxel);
        return vis;
    }

    vis.solidColor = def ? def->color : ColorRGB{ 180, 180, 180 };
    return vis;
}

bool IsNeighborOpaqueSolid(
    const VoxelCoord& coord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache) {

    const VoxelBlock* neighbor = map.FindBlock(coord);
    if (!neighbor) {
        return false;
    }
    if (neighbor->useCustomColor) {
        return true;
    }
    const BlockDefinition* def = registry.Find(neighbor->blockId);
    const std::string& modelPath = !neighbor->modelPath.empty()
        ? neighbor->modelPath
        : (def ? def->defaultModelPath : std::string{});
    return modelPath.empty() || modelCache.GetOrLoad(modelPath) == nullptr;
}

void AppendSolidCubeFace(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const float xs[2],
    const float ys[2],
    const float zs[2],
    const CubeFaceSpec& face,
    const ColorRGB& color) {

    static constexpr float kCornerU[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    static constexpr float kCornerV[4] = { 1.0f, 0.0f, 0.0f, 1.0f };

    acc.EnsureCapacity(4, dstMeshes);
    const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
    const COLOR_U8 dif = GetColorU8(color.r, color.g, color.b, 255);
    const COLOR_U8 spc = GetColorU8(40, 40, 40, 255);

    for (size_t c = 0; c < 4; ++c) {
        VERTEX3D v{};
        v.pos = VGet(xs[face.corners[c][0]], ys[face.corners[c][1]], zs[face.corners[c][2]]);
        v.norm = face.normal;
        v.dif = dif;
        v.spc = spc;
        v.u = kCornerU[c];
        v.v = kCornerV[c];
        acc.vertices.push_back(v);
    }

    acc.indices.push_back(base + 0);
    acc.indices.push_back(base + 1);
    acc.indices.push_back(base + 2);
    acc.indices.push_back(base + 0);
    acc.indices.push_back(base + 2);
    acc.indices.push_back(base + 3);
}

void AppendTransformedModel(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const ModelData3D& model,
    const MATRIX& world) {

    for (const auto& mesh : model.meshes) {
        if (mesh.vertices.empty() || mesh.indices.size() < 3 || mesh.vertices.size() > kMaxVerticesPerBatch) {
            continue;
        }
        acc.EnsureCapacity(mesh.vertices.size(), dstMeshes);
        const unsigned short base = static_cast<unsigned short>(acc.vertices.size());

        for (const auto& src : mesh.vertices) {
            VERTEX3D v = src;
            v.pos = VTransform(src.pos, world);
            VECTOR n = VTransformSR(src.norm, world);
            const float nLen = VSize(n);
            v.norm = (nLen > 1e-6f) ? VScale(n, 1.0f / nLen) : VGet(0.0f, 1.0f, 0.0f);
            acc.vertices.push_back(v);
        }
        for (unsigned short idx : mesh.indices) {
            acc.indices.push_back(static_cast<unsigned short>(base + idx));
        }
    }
}

void AppendArrowPrism(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const VECTOR& p0,
    const VECTOR& p1,
    const VECTOR& p2,
    const VECTOR& p3,
    const VECTOR& tip,
    const COLOR_U8& color) {

    acc.EnsureCapacity(5, dstMeshes);
    const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
    const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 255);
    const VECTOR pts[5] = { p0, p1, p2, p3, tip };
    for (const VECTOR& pt : pts) {
        VERTEX3D v{};
        v.pos = pt;
        v.norm = norm;
        v.dif = color;
        v.spc = spc;
        acc.vertices.push_back(v);
    }

    // Four side triangles (double-sided visually robust pyramid) + base quad
    const unsigned short tris[18] = {
        0, 1, 4,  1, 2, 4,  2, 3, 4,  3, 0, 4,
        0, 3, 2,  0, 2, 1
    };
    for (unsigned short t : tris) {
        acc.indices.push_back(static_cast<unsigned short>(base + t));
    }
}

void AppendOrientationArrow(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const VoxelCoord& coord,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    float voxelSize) {

    const MATRIX world = GetVoxelWorldMatrix(coord, voxelSize, facing, quarterTurn);
    const float stemLen = voxelSize * 0.72f;
    const float headBase = voxelSize * 0.48f;
    const float shaftHalf = voxelSize * 0.045f;
    const float headHalf = voxelSize * 0.13f;
    const float upLen = voxelSize * 0.34f;

    const COLOR_U8 yellow = GetColorU8(255, 230, 80, 255);
    const COLOR_U8 magenta = GetColorU8(255, 140, 255, 255);

    // Forward arrow pyramid (+Z)
    AppendArrowPrism(
        acc, dstMeshes,
        VTransform(VGet(-headHalf, -shaftHalf, headBase), world),
        VTransform(VGet(-headHalf,  shaftHalf, headBase), world),
        VTransform(VGet( headHalf,  shaftHalf, headBase), world),
        VTransform(VGet( headHalf, -shaftHalf, headBase), world),
        VTransform(VGet(0.0f, 0.0f, stemLen), world),
        yellow);

    // Shaft pyramid from center to head
    AppendArrowPrism(
        acc, dstMeshes,
        VTransform(VGet(-shaftHalf, -shaftHalf, 0.0f), world),
        VTransform(VGet(-shaftHalf,  shaftHalf, 0.0f), world),
        VTransform(VGet( shaftHalf,  shaftHalf, 0.0f), world),
        VTransform(VGet( shaftHalf, -shaftHalf, 0.0f), world),
        VTransform(VGet(0.0f, 0.0f, stemLen), world),
        yellow);

    // Local-up marker pyramid (+Y)
    AppendArrowPrism(
        acc, dstMeshes,
        VTransform(VGet(-shaftHalf, 0.0f, headBase * 0.5f - shaftHalf), world),
        VTransform(VGet(-shaftHalf, 0.0f, headBase * 0.5f + shaftHalf), world),
        VTransform(VGet( shaftHalf, 0.0f, headBase * 0.5f + shaftHalf), world),
        VTransform(VGet( shaftHalf, 0.0f, headBase * 0.5f - shaftHalf), world),
        VTransform(VGet(0.0f, upLen, headBase * 0.5f), world),
        magenta);
}

} // namespace

namespace VoxelChunkMeshBuilder {

bool BuildChunk(
    const VoxelChunkCoord& chunkCoord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    ChunkRenderData& outData) {

    const VoxelChunkOccupancy* occ = map.FindChunkOccupancy(chunkCoord);
    if (!occ || occ->count == 0) {
        return false;
    }

    const float s = map.GetVoxelSize();
    const float half = s * 0.5f;
    const int baseX = chunkCoord.cx * VoxelMap::CHUNK_SIZE;
    const int baseY = chunkCoord.cy * VoxelMap::CHUNK_SIZE;
    const int baseZ = chunkCoord.cz * VoxelMap::CHUNK_SIZE;

    outData = ChunkRenderData{};
    // Slight padding keeps external/rotated meshes safely inside the frustum test box.
    outData.worldMin = VGet(
        (static_cast<float>(baseX) - 0.75f) * s,
        (static_cast<float>(baseY) - 0.75f) * s,
        (static_cast<float>(baseZ) - 0.75f) * s);
    outData.worldMax = VGet(
        (static_cast<float>(baseX + VoxelMap::CHUNK_SIZE) + 0.25f) * s,
        (static_cast<float>(baseY + VoxelMap::CHUNK_SIZE) + 0.25f) * s,
        (static_cast<float>(baseZ + VoxelMap::CHUNK_SIZE) + 0.25f) * s);

    CpuMeshAccumulator solidAcc;
    CpuMeshAccumulator userVoxelAcc;
    CpuMeshAccumulator orientationAcc;
    const auto& faces = GetCubeFaceSpecs();

    for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
        uint64_t bits = occ->bits[w];
        while (bits != 0) {
            const int bit = std::countr_zero(bits);
            bits &= (bits - 1);
            const int idx = static_cast<int>(w * 64) + bit;
            const VoxelCoord coord{
                baseX + (idx & 15),
                baseY + ((idx >> 8) & 15),
                baseZ + ((idx >> 4) & 15)
            };

            const VoxelBlock* block = map.FindBlock(coord);
            if (!block) {
                continue;
            }

            if (block->hasOrientation) {
                AppendOrientationArrow(
                    orientationAcc,
                    outData.orientationMeshes,
                    coord,
                    block->facing,
                    block->quarterTurn,
                    s);
            }

            const ResolvedBlockVisual vis = ResolveBlockVisual(*block, registry, modelCache);
            if (vis.isOpaqueSolidCube) {
                const float cx = static_cast<float>(coord.x) * s;
                const float cy = static_cast<float>(coord.y) * s;
                const float cz = static_cast<float>(coord.z) * s;
                const float xs[2] = { cx - half, cx + half };
                const float ys[2] = { cy - half, cy + half };
                const float zs[2] = { cz - half, cz + half };

                for (const auto& face : faces) {
                    const VoxelCoord nb{ coord.x + face.dx, coord.y + face.dy, coord.z + face.dz };
                    if (IsNeighborOpaqueSolid(nb, map, registry, modelCache)) {
                        continue;
                    }
                    AppendSolidCubeFace(solidAcc, outData.solidMeshes, xs, ys, zs, face, vis.solidColor);
                }
            }
            else if (vis.model) {
                MATRIX world = GetVoxelWorldMatrix(coord, s, block->facing, block->quarterTurn);
                if (vis.isUserVoxel) {
                    if (s != 1.0f) {
                        world = MMult(MGetScale(VGet(s, s, s)), world);
                    }
                    AppendTransformedModel(userVoxelAcc, outData.userVoxelMeshes, *vis.model, world);
                }
                else {
                    outData.externalModels.push_back({ vis.model, world });
                }
            }
        }
    }

    solidAcc.FlushTo(outData.solidMeshes);
    userVoxelAcc.FlushTo(outData.userVoxelMeshes);
    orientationAcc.FlushTo(outData.orientationMeshes);
    return true;
}

} // namespace VoxelChunkMeshBuilder
} // namespace Core3D
