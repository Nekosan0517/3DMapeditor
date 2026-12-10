#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelChunkMeshBuilder.h"

#include "core3d/VoxelOrientation.h"
#include <algorithm>
#include <array>
#include <bit>
#include <unordered_map>

namespace Core3D {

namespace {

constexpr size_t kMaxVerticesPerBatch = 60000;
// Bake tiny greedy-meshed user blocks into chunk VB (1 draw call); draw detailed ones via shared GPU VB.
constexpr size_t kMaxBakedUserVoxelVertices = 256;

struct CubeFaceSpec {
    int dx, dy, dz;
    VECTOR normal;
    std::array<std::array<int, 3>, 4> corners;
};

const std::array<CubeFaceSpec, 6>& GetCubeFaceSpecs() {
    static const std::array<CubeFaceSpec, 6> kFaces = {{
        {  0,  0, -1, VGet( 0.0f,  0.0f, -1.0f), {{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }} },
        {  0,  0,  1, VGet( 0.0f,  0.0f,  1.0f), {{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} }} },
        { -1,  0,  0, VGet(-1.0f,  0.0f,  0.0f), {{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} }} },
        {  1,  0,  0, VGet( 1.0f,  0.0f,  0.0f), {{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} }} },
        {  0,  1,  0, VGet( 0.0f,  1.0f,  0.0f), {{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} }} },
        {  0, -1,  0, VGet( 0.0f, -1.0f,  0.0f), {{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} }} },
    }};
    return kFaces;
}

struct CpuMeshAccumulator {
    std::vector<VERTEX3D> vertices;
    std::vector<unsigned short> indices;

    void FlushTo(std::vector<GpuSubMesh>& dst) {
        if (!vertices.empty() && indices.size() >= 3) {
            GpuSubMesh sub;
            if (sub.Upload(vertices, indices)) {
                dst.push_back(std::move(sub));
            }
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
    uint8_t localOpaqueFaceMask = 0x3Fu;
};

using DefVisualCache = std::unordered_map<std::string, ResolvedBlockVisual>;

const ResolvedBlockVisual& ResolveByBlockId(
    const std::string& blockId,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    DefVisualCache& cache) {

    if (auto it = cache.find(blockId); it != cache.end()) {
        return it->second;
    }
    ResolvedBlockVisual vis;
    const BlockDefinition* def = registry.Find(blockId);
    if (def && !def->defaultModelPath.empty()) {
        vis.model = modelCache.GetOrLoad(def->defaultModelPath);
    }
    if (vis.model) {
        vis.isOpaqueSolidCube = false;
        vis.isUserVoxel = (def && def->sourceKind == BlockSourceKind::UserVoxel);
        vis.localOpaqueFaceMask = vis.isUserVoxel ? vis.model->opaqueFaceMask : 0u;
    }
    else {
        vis.solidColor = def ? def->color : ColorRGB{ 180, 180, 180 };
        vis.localOpaqueFaceMask = 0x3Fu;
    }
    return cache.emplace(blockId, std::move(vis)).first->second;
}

ResolvedBlockVisual ResolveBlockVisual(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    DefVisualCache& cache) {

    if (block.useCustomColor) {
        ResolvedBlockVisual vis;
        vis.solidColor = block.customColor;
        return vis;
    }
    if (!block.modelPath.empty()) {
        if (auto m = modelCache.GetOrLoad(block.modelPath)) {
            const BlockDefinition* def = registry.Find(block.blockId);
            ResolvedBlockVisual vis;
            vis.isOpaqueSolidCube = false;
            vis.model = std::move(m);
            vis.isUserVoxel = (def && def->sourceKind == BlockSourceKind::UserVoxel);
            vis.localOpaqueFaceMask = vis.isUserVoxel ? vis.model->opaqueFaceMask : 0u;
            return vis;
        }
    }
    return ResolveByBlockId(block.blockId, registry, modelCache, cache);
}

uint8_t ComputeVisibleWorldFaceMask(
    const VoxelCoord& coord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    DefVisualCache& cache) {

    const auto& faces = GetCubeFaceSpecs();
    uint8_t visibleMask = 0u;
    for (uint8_t wf = 0; wf < 6; ++wf) {
        const VoxelBlock* nb = map.FindBlock({ coord.x + faces[wf].dx, coord.y + faces[wf].dy, coord.z + faces[wf].dz });
        if (!nb) {
            visibleMask |= static_cast<uint8_t>(1u << wf);
            continue;
        }
        const uint8_t localOpaque = ResolveBlockVisual(*nb, registry, modelCache, cache).localOpaqueFaceMask;
        const uint8_t worldOpaque = RotateFaceMaskToWorld(localOpaque, nb->facing, nb->quarterTurn);
        if ((worldOpaque & (1u << (wf ^ 1u))) == 0) {
            visibleMask |= static_cast<uint8_t>(1u << wf);
        }
    }
    return visibleMask;
}

void AppendSolidCubeFace(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const float xs[2], const float ys[2], const float zs[2],
    const CubeFaceSpec& face,
    const ColorRGB& color) {

    static constexpr float kCornerU[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    static constexpr float kCornerV[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
    static constexpr unsigned short kQuadIdx[6] = { 0, 1, 2, 0, 2, 3 };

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
    for (unsigned short qi : kQuadIdx) {
        acc.indices.push_back(static_cast<unsigned short>(base + qi));
    }
}

void AppendTransformedModelMasked(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const ModelData3D& model,
    const MATRIX& world,
    float invScale,
    uint8_t visibleLocalFaceMask) {

    for (const auto& mesh : model.meshes) {
        if (mesh.vertices.empty() || mesh.indices.size() < 3 || mesh.vertices.size() > kMaxVerticesPerBatch) {
            continue;
        }
        if (mesh.faceGroup >= 0 && (visibleLocalFaceMask & (1u << mesh.faceGroup)) == 0) {
            continue;
        }
        acc.EnsureCapacity(mesh.vertices.size(), dstMeshes);
        const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
        acc.vertices.reserve(acc.vertices.size() + mesh.vertices.size());
        acc.indices.reserve(acc.indices.size() + mesh.indices.size());

        for (const auto& src : mesh.vertices) {
            VERTEX3D v = src;
            v.pos = VTransform(src.pos, world);
            const VECTOR n = VTransformSR(src.norm, world);
            v.norm = (invScale == 1.0f) ? n : VScale(n, invScale);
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
    const VECTOR pts[5],
    const COLOR_U8& color) {

    static constexpr unsigned short kTris[18] = {
        0, 1, 4,  1, 2, 4,  2, 3, 4,  3, 0, 4,  0, 3, 2,  0, 2, 1
    };
    acc.EnsureCapacity(5, dstMeshes);
    const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
    const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 255);
    for (int i = 0; i < 5; ++i) {
        VERTEX3D v{};
        v.pos = pts[i];
        v.norm = norm;
        v.dif = color;
        v.spc = spc;
        acc.vertices.push_back(v);
    }
    for (unsigned short t : kTris) {
        acc.indices.push_back(static_cast<unsigned short>(base + t));
    }
}

void AppendOrientationArrow(
    CpuMeshAccumulator& acc,
    std::vector<GpuSubMesh>& dstMeshes,
    const VoxelCoord& coord,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    float s) {

    const MATRIX w = GetVoxelWorldMatrix(coord, s, facing, quarterTurn);
    const float stem = s * 0.72f, headZ = s * 0.48f, sh = s * 0.045f, hh = s * 0.13f, up = s * 0.34f;
    const COLOR_U8 yellow = GetColorU8(255, 230, 80, 255);
    const COLOR_U8 magenta = GetColorU8(255, 140, 255, 255);
    const VECTOR tip = VTransform(VGet(0.0f, 0.0f, stem), w);

    const VECTOR headPts[5] = {
        VTransform(VGet(-hh, -sh, headZ), w), VTransform(VGet(-hh, sh, headZ), w),
        VTransform(VGet( hh,  sh, headZ), w), VTransform(VGet( hh, -sh, headZ), w), tip
    };
    const VECTOR shaftPts[5] = {
        VTransform(VGet(-sh, -sh, 0.0f), w), VTransform(VGet(-sh, sh, 0.0f), w),
        VTransform(VGet( sh,  sh, 0.0f), w), VTransform(VGet( sh, -sh, 0.0f), w), tip
    };
    const VECTOR upPts[5] = {
        VTransform(VGet(-sh, 0.0f, headZ * 0.5f - sh), w), VTransform(VGet(-sh, 0.0f, headZ * 0.5f + sh), w),
        VTransform(VGet( sh, 0.0f, headZ * 0.5f + sh), w), VTransform(VGet( sh, 0.0f, headZ * 0.5f - sh), w),
        VTransform(VGet(0.0f, up, headZ * 0.5f), w)
    };
    AppendArrowPrism(acc, dstMeshes, headPts, yellow);
    AppendArrowPrism(acc, dstMeshes, shaftPts, yellow);
    AppendArrowPrism(acc, dstMeshes, upPts, magenta);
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
    const float invS = (s != 1.0f && s > 1e-6f) ? (1.0f / s) : 1.0f;
    const float half = s * 0.5f;
    const int baseX = chunkCoord.cx * VoxelMap::CHUNK_SIZE;
    const int baseY = chunkCoord.cy * VoxelMap::CHUNK_SIZE;
    const int baseZ = chunkCoord.cz * VoxelMap::CHUNK_SIZE;

    outData = ChunkRenderData{};
    outData.worldMin = VGet((static_cast<float>(baseX) - 0.75f) * s, (static_cast<float>(baseY) - 0.75f) * s, (static_cast<float>(baseZ) - 0.75f) * s);
    outData.worldMax = VGet((static_cast<float>(baseX + VoxelMap::CHUNK_SIZE) + 0.25f) * s, (static_cast<float>(baseY + VoxelMap::CHUNK_SIZE) + 0.25f) * s, (static_cast<float>(baseZ + VoxelMap::CHUNK_SIZE) + 0.25f) * s);

    CpuMeshAccumulator solidAcc, userVoxelAcc, orientationAcc;
    DefVisualCache visualCache;
    const auto& faces = GetCubeFaceSpecs();

    for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
        uint64_t bits = occ->bits[w];
        while (bits != 0) {
            const int idx = static_cast<int>(w * 64) + std::countr_zero(bits);
            bits &= (bits - 1);
            const VoxelCoord coord{ baseX + (idx & 15), baseY + ((idx >> 8) & 15), baseZ + ((idx >> 4) & 15) };
            const VoxelBlock* block = map.FindBlock(coord);
            if (!block) continue;

            const ResolvedBlockVisual vis = ResolveBlockVisual(*block, registry, modelCache, visualCache);
            const uint8_t visibleWorldMask = ComputeVisibleWorldFaceMask(coord, map, registry, modelCache, visualCache);

            if (block->hasOrientation && visibleWorldMask != 0) {
                AppendOrientationArrow(orientationAcc, outData.orientationMeshes, coord, block->facing, block->quarterTurn, s);
            }
            if (vis.isOpaqueSolidCube) {
                if (visibleWorldMask == 0) continue;
                const float cx = static_cast<float>(coord.x) * s, cy = static_cast<float>(coord.y) * s, cz = static_cast<float>(coord.z) * s;
                const float xs[2] = { cx - half, cx + half }, ys[2] = { cy - half, cy + half }, zs[2] = { cz - half, cz + half };
                for (uint8_t wf = 0; wf < 6; ++wf) {
                    if ((visibleWorldMask & (1u << wf)) != 0) {
                        AppendSolidCubeFace(solidAcc, outData.solidMeshes, xs, ys, zs, faces[wf], vis.solidColor);
                    }
                }
            }
            else if (vis.model) {
                MATRIX world = GetVoxelWorldMatrix(coord, s, block->facing, block->quarterTurn);
                if (vis.isUserVoxel) {
                    if (visibleWorldMask == 0) continue;
                    if (s != 1.0f) world = MMult(MGetScale(VGet(s, s, s)), world);
                    const uint8_t visibleLocalMask = vis.model->isVoxelFacePartitioned
                        ? ProjectWorldFaceMaskToLocal(visibleWorldMask, block->facing, block->quarterTurn)
                        : 0x3Fu;

                    size_t visibleVerts = 0;
                    for (const auto& mesh : vis.model->meshes) {
                        if (mesh.faceGroup < 0 || (visibleLocalMask & (1u << mesh.faceGroup)) != 0) {
                            visibleVerts += mesh.vertices.size();
                        }
                    }
                    if (visibleVerts == 0) continue;
                    if (visibleVerts <= kMaxBakedUserVoxelVertices) {
                        AppendTransformedModelMasked(userVoxelAcc, outData.userVoxelMeshes, *vis.model, world, invS, visibleLocalMask);
                    }
                    else {
                        outData.userVoxelInstances.push_back({ vis.model, world, visibleLocalMask, true });
                    }
                }
                else {
                    outData.externalModels.push_back({ vis.model, world });
                }
            }
        }
    }

    if (outData.userVoxelInstances.size() > 1) {
        std::sort(outData.userVoxelInstances.begin(), outData.userVoxelInstances.end(),
            [](const ChunkUserVoxelInstance& a, const ChunkUserVoxelInstance& b) {
                if (a.model.get() != b.model.get()) return a.model.get() < b.model.get();
                return a.visibleLocalFaceMask < b.visibleLocalFaceMask;
            });
    }

    solidAcc.FlushTo(outData.solidMeshes);
    userVoxelAcc.FlushTo(outData.userVoxelMeshes);
    orientationAcc.FlushTo(outData.orientationMeshes);
    return true;
}

} // namespace VoxelChunkMeshBuilder
} // namespace Core3D
