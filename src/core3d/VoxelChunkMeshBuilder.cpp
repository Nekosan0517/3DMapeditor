#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelChunkMeshBuilder.h"

#include "core3d/BlockVisualResolver.h"
#include "core3d/Math3D.h"
#include "core3d/VoxelFaceTable.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTransform.h"
#include <algorithm>
#include <array>
#include <bit>

namespace Core3D {

namespace {

constexpr size_t kMaxVerticesPerBatch = 60000;
// Bake greedy-meshed user blocks up to this vertex count into chunk VB (1 draw call + baked lighting).
constexpr size_t kMaxBakedUserVoxelVertices = 1024;
constexpr int kPaddedDim = VoxelMap::CHUNK_SIZE + 2; // 18x18x18 padded chunk grid

inline size_t PaddedIndex(int lx, int ly, int lz) noexcept {
    return static_cast<size_t>(((ly + 1) * kPaddedDim + (lz + 1)) * kPaddedDim + (lx + 1));
}

struct CpuMeshAccumulator {
    std::vector<Vertex3D> vertices;
    std::vector<unsigned short> indices;
    const ChunkBuildLightingParams* lighting = nullptr;

    void FlushTo(std::vector<GpuMeshBuffer>& dst) {
        if (!vertices.empty() && indices.size() >= 3) {
            GpuMeshBuffer sub;
            if (sub.Upload(vertices, indices)) dst.push_back(std::move(sub));
        }
        vertices.clear();
        indices.clear();
    }

    void EnsureCapacity(size_t addVerts, std::vector<GpuMeshBuffer>& dst) {
        if (vertices.size() + addVerts > kMaxVerticesPerBatch && !vertices.empty()) FlushTo(dst);
    }
};

uint8_t ComputeVisibleWorldFaceMaskFromGrid(
    int lx, int ly, int lz,
    const std::array<uint8_t, kPaddedDim * kPaddedDim * kPaddedDim>& opaqueGrid) noexcept {

    uint8_t visibleMask = 0u;
    for (uint8_t wf = 0; wf < 6; ++wf) {
        const auto& f = kVoxelFaces[wf];
        const uint8_t worldOpaque = opaqueGrid[PaddedIndex(lx + f.dx, ly + f.dy, lz + f.dz)];
        if ((worldOpaque & (1u << (wf ^ 1u))) == 0u) {
            visibleMask |= static_cast<uint8_t>(1u << wf);
        }
    }
    return visibleMask;
}

void EmitSolidCube(
    CpuMeshAccumulator& acc, std::vector<GpuMeshBuffer>& dstMeshes,
    const VoxelCoord& coord, const VoxelBounds& bounds, float s, uint8_t visibleWorldMask, const ColorRGB& color) {

    const float half = s * 0.5f;
    Vec3 bMin{}, bMax{};
    BoundsToWorldAABB(bounds, s, half, bMin, bMax);
    const float xs[2] = { bMin.x, bMax.x }, ys[2] = { bMin.y, bMax.y }, zs[2] = { bMin.z, bMax.z };
    const ColorU8 dif = MakeColorU8(color.r, color.g, color.b, 255);

    for (uint8_t wf = 0; wf < 6; ++wf) {
        if ((visibleWorldMask & (1u << wf)) == 0) continue;
        const auto& face = kVoxelFaces[wf];
        const Vec3 norm = face.Normal();
        acc.EnsureCapacity(4, dstMeshes);
        const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
        for (size_t c = 0; c < 4; ++c) {
            const Vec3 pos(xs[face.corners[c][0]], ys[face.corners[c][1]], zs[face.corners[c][2]]);
            acc.vertices.push_back(MakeMeshVertex(pos, norm, dif, kVoxelQuadCornerU[c], kVoxelQuadCornerV[c]));
        }
        if (acc.lighting && acc.lighting->bakeLighting) {
            VoxelLightBaker::BakeSolidCubeFace(acc.vertices, base, coord, static_cast<int>(wf), *acc.lighting);
        }
        for (unsigned short qi : kVoxelQuadIndices) acc.indices.push_back(static_cast<unsigned short>(base + qi));
    }
}

void AppendTransformedMeshListMasked(
    CpuMeshAccumulator& acc, std::vector<GpuMeshBuffer>& dstMeshes,
    const VoxelCoord& coord,
    const std::vector<MeshData3D>& meshList, const Mat4& world, float invScale, uint8_t visibleLocalFaceMask) {

    for (const auto& mesh : meshList) {
        if (mesh.vertices.empty() || mesh.indices.size() < 3 || mesh.vertices.size() > kMaxVerticesPerBatch) continue;
        if (mesh.faceGroup >= 0 && (visibleLocalFaceMask & (1u << mesh.faceGroup)) == 0) continue;

        acc.EnsureCapacity(mesh.vertices.size(), dstMeshes);
        const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
        acc.vertices.reserve(acc.vertices.size() + mesh.vertices.size());
        acc.indices.reserve(acc.indices.size() + mesh.indices.size());

        for (const auto& src : mesh.vertices) {
            Vertex3D v = src;
            v.pos = TransformPoint(world, src.pos);
            const Vec3 n = TransformDirection(world, src.norm);
            v.norm = (invScale == 1.0f) ? n : (n * invScale);
            acc.vertices.push_back(v);
        }
        if (acc.lighting && acc.lighting->bakeLighting) {
            VoxelLightBaker::BakeBlockVertices(acc.vertices, base, coord, *acc.lighting);
        }
        for (unsigned short idx : mesh.indices) acc.indices.push_back(static_cast<unsigned short>(base + idx));
    }
}

size_t CountVisibleVertices(const std::vector<MeshData3D>& meshList, uint8_t visibleLocalFaceMask) {
    size_t count = 0;
    for (const auto& mesh : meshList) {
        if (mesh.faceGroup < 0 || (visibleLocalFaceMask & (1u << mesh.faceGroup)) != 0) count += mesh.vertices.size();
    }
    return count;
}

void EmitUserVoxelMeshList(
    const VoxelCoord& coord,
    const std::shared_ptr<const ModelData3D>& model,
    const std::vector<MeshData3D>& meshList,
    const Mat4& world, float invS, uint8_t visibleLocalMask, bool emissiveMeshesOnly,
    CpuMeshAccumulator& acc, std::vector<GpuMeshBuffer>& dstMeshes,
    std::vector<ChunkUserVoxelInstance>& dstInstances) {

    const size_t visibleVerts = CountVisibleVertices(meshList, visibleLocalMask);
    if (visibleVerts == 0) return;
    if (visibleVerts <= kMaxBakedUserVoxelVertices) {
        AppendTransformedMeshListMasked(acc, dstMeshes, coord, meshList, world, invS, visibleLocalMask);
    }
    else {
        dstInstances.push_back({ model, world, visibleLocalMask, emissiveMeshesOnly });
    }
}

void EmitModelOrUserVoxel(
    const VoxelCoord& coord, const VoxelBlock& block, const ResolvedBlockVisual& vis,
    uint8_t visibleWorldMask, float s, float invS,
    CpuMeshAccumulator& litAcc, std::vector<GpuMeshBuffer>& dstLitMeshes,
    std::vector<ChunkUserVoxelInstance>& dstLitInstances,
    CpuMeshAccumulator& emissiveAcc, std::vector<GpuMeshBuffer>& dstEmissiveMeshes,
    std::vector<ChunkUserVoxelInstance>& dstEmissiveInstances,
    ChunkRenderData& outData) {

    Mat4 world = GetVoxelWorldMatrix(coord, block.footprint, s, block.facing, block.quarterTurn);
    if (!vis.isUserVoxel) {
        Mat4 local = vis.localMatrix;
        if (s != 1.0f) {
            local = Mat4Scale(s) * local;
        }
        outData.externalModels.push_back({ vis.model, world * local });
        return;
    }
    if (visibleWorldMask == 0) return;
    if (s != 1.0f) world = world * Mat4Scale(s);

    const uint8_t visibleLocalMask = vis.model->isVoxelFacePartitioned
        ? ProjectWorldFaceMaskToLocal(visibleWorldMask, block.facing, block.quarterTurn)
        : kAllVoxelFacesMask;

    if (!vis.model->meshes.empty()) {
        if (vis.isEmissive) {
            EmitUserVoxelMeshList(coord, vis.model, vis.model->meshes, world, invS, visibleLocalMask, false,
                emissiveAcc, dstEmissiveMeshes, dstEmissiveInstances);
        }
        else {
            EmitUserVoxelMeshList(coord, vis.model, vis.model->meshes, world, invS, visibleLocalMask, false,
                litAcc, dstLitMeshes, dstLitInstances);
        }
    }
    if (vis.model->HasEmissiveMeshes()) {
        EmitUserVoxelMeshList(coord, vis.model, vis.model->emissiveMeshes, world, invS, visibleLocalMask, true,
            emissiveAcc, dstEmissiveMeshes, dstEmissiveInstances);
    }
}

void AppendArrowPrism(CpuMeshAccumulator& acc, std::vector<GpuMeshBuffer>& dstMeshes, const Vec3 pts[5], const ColorU8& color) {
    static constexpr unsigned short kTris[18] = { 0,1,4, 1,2,4, 2,3,4, 3,0,4, 0,3,2, 0,2,1 };
    acc.EnsureCapacity(5, dstMeshes);
    const unsigned short base = static_cast<unsigned short>(acc.vertices.size());
    const Vec3 norm(0.0f, 1.0f, 0.0f);
    for (int i = 0; i < 5; ++i) acc.vertices.push_back(MakeMeshVertex(pts[i], norm, color));
    for (unsigned short t : kTris) acc.indices.push_back(static_cast<unsigned short>(base + t));
}

void AppendOrientationArrow(
    CpuMeshAccumulator& acc, std::vector<GpuMeshBuffer>& dstMeshes,
    const VoxelCoord& coord, BlockFootprint footprint, BlockFacing facing, BlockQuarterTurn quarterTurn, float s) {

    using namespace OrientationArrowLayout;
    const Mat4 w = GetVoxelWorldMatrix(coord, footprint, s, facing, quarterTurn);
    const float stem = s * kStemLenRatio, headZ = s * kHeadBaseRatio;
    const float sh = s * kPrismShaftHalfWidthRatio, hh = s * kPrismHeadHalfWidthRatio, up = s * kUpMarkerLenRatio;
    const ColorU8 yellow = MakeColorU8(kChunkArrowColor.r, kChunkArrowColor.g, kChunkArrowColor.b, 255);
    const ColorU8 magenta = MakeColorU8(kUpColor.r, kUpColor.g, kUpColor.b, 255);
    const Vec3 tip = TransformPoint(w, Vec3(0.0f, 0.0f, stem));

    const Vec3 headPts[5] = {
        TransformPoint(w, Vec3(-hh, -sh, headZ)), TransformPoint(w, Vec3(-hh, sh, headZ)),
        TransformPoint(w, Vec3( hh,  sh, headZ)), TransformPoint(w, Vec3( hh, -sh, headZ)), tip
    };
    const Vec3 shaftPts[5] = {
        TransformPoint(w, Vec3(-sh, -sh, 0.0f)), TransformPoint(w, Vec3(-sh, sh, 0.0f)),
        TransformPoint(w, Vec3( sh,  sh, 0.0f)), TransformPoint(w, Vec3( sh, -sh, 0.0f)), tip
    };
    const Vec3 upPts[5] = {
        TransformPoint(w, Vec3(-sh, 0.0f, headZ * 0.5f - sh)), TransformPoint(w, Vec3(-sh, 0.0f, headZ * 0.5f + sh)),
        TransformPoint(w, Vec3( sh, 0.0f, headZ * 0.5f + sh)), TransformPoint(w, Vec3( sh, 0.0f, headZ * 0.5f - sh)),
        TransformPoint(w, Vec3(0.0f, up, headZ * 0.5f))
    };
    AppendArrowPrism(acc, dstMeshes, headPts, yellow);
    AppendArrowPrism(acc, dstMeshes, shaftPts, yellow);
    AppendArrowPrism(acc, dstMeshes, upPts, magenta);
}

} // namespace

namespace VoxelChunkMeshBuilder {

bool BuildChunk(
    const VoxelChunkCoord& chunkCoord, const VoxelMap& map,
    const BlockRegistry& registry, ModelCache& modelCache,
    const ChunkBuildLightingParams& lighting, ChunkRenderData& outData) {

    const VoxelChunkOccupancy* occ = map.FindChunkOccupancy(chunkCoord);
    if (!occ || occ->count == 0) return false;

    const float s = map.GetVoxelSize();
    const float invS = (s != 1.0f && s > 1e-6f) ? (1.0f / s) : 1.0f;
    const int baseX = chunkCoord.cx * VoxelMap::CHUNK_SIZE;
    const int baseY = chunkCoord.cy * VoxelMap::CHUNK_SIZE;
    const int baseZ = chunkCoord.cz * VoxelMap::CHUNK_SIZE;

    outData = ChunkRenderData{};
    outData.worldMin = Vec3((static_cast<float>(baseX) - 0.75f) * s, (static_cast<float>(baseY) - 0.75f) * s, (static_cast<float>(baseZ) - 0.75f) * s);
    outData.worldMax = Vec3((static_cast<float>(baseX + VoxelMap::CHUNK_SIZE) + 0.25f) * s, (static_cast<float>(baseY + VoxelMap::CHUNK_SIZE) + 0.25f) * s, (static_cast<float>(baseZ + VoxelMap::CHUNK_SIZE) + 0.25f) * s);

    CpuMeshAccumulator solidAcc, userVoxelAcc, emissiveSolidAcc, emissiveUserVoxelAcc, orientationAcc;
    solidAcc.lighting = &lighting;
    userVoxelAcc.lighting = &lighting;
    BlockVisualCache visualCache;
    ResolvedBlockVisual scratchVis;

    // Pre-populate 18x18x18 padded world opaque face mask grid for O(1) neighbor face culling.
    std::array<uint8_t, kPaddedDim * kPaddedDim * kPaddedDim> opaqueGrid{};
    struct ActiveBlockEntry {
        int lx, ly, lz;
        VoxelCoord coord;
        const VoxelBlock* block;
    };
    std::vector<ActiveBlockEntry> activeBlocks;
    activeBlocks.reserve(occ->count);

    for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
        for (uint64_t bits = occ->bits[w]; bits != 0; bits &= (bits - 1)) {
            const int idx = static_cast<int>(w * 64) + std::countr_zero(bits);
            const int lx = idx & 15, ly = (idx >> 8) & 15, lz = (idx >> 4) & 15;
            const VoxelCoord coord{ baseX + lx, baseY + ly, baseZ + lz };
            const VoxelBlock* block = map.FindBlock(coord);
            if (!block) continue;
            const ResolvedBlockVisual& vis = ResolveBlockVisualRef(*block, registry, modelCache, visualCache, scratchVis);
            opaqueGrid[PaddedIndex(lx, ly, lz)] = block->footprint.IsUnit()
                ? RotateFaceMaskToWorld(vis.localOpaqueFaceMask, block->facing, block->quarterTurn)
                : 0u;
            activeBlocks.push_back({ lx, ly, lz, coord, block });
        }
    }

    // Populate 6 neighbor chunk border slices into the 1-cell padding.
    for (int wf = 0; wf < 6; ++wf) {
        const auto& f = kVoxelFaces[wf];
        const VoxelChunkCoord ncc{ chunkCoord.cx + f.dx, chunkCoord.cy + f.dy, chunkCoord.cz + f.dz };
        const VoxelChunkOccupancy* nOcc = map.FindChunkOccupancy(ncc);
        if (!nOcc || nOcc->count == 0) continue;
        const int fixedAxis = f.axis;
        const int nLocalFixed = (f.dx + f.dy + f.dz > 0) ? 0 : (VoxelMap::CHUNK_SIZE - 1);
        const int dstLocalFixed = (f.dx + f.dy + f.dz > 0) ? VoxelMap::CHUNK_SIZE : -1;
        const int nBaseX = ncc.cx * VoxelMap::CHUNK_SIZE, nBaseY = ncc.cy * VoxelMap::CHUNK_SIZE, nBaseZ = ncc.cz * VoxelMap::CHUNK_SIZE;
        for (int v = 0; v < VoxelMap::CHUNK_SIZE; ++v) {
            for (int u = 0; u < VoxelMap::CHUNK_SIZE; ++u) {
                int np[3]{}, dp[3]{};
                np[fixedAxis] = nLocalFixed; np[f.uAxis] = u; np[f.vAxis] = v;
                dp[fixedAxis] = dstLocalFixed; dp[f.uAxis] = u; dp[f.vAxis] = v;
                if (!nOcc->Test(np[0], np[1], np[2])) continue;
                const VoxelBlock* nb = map.FindBlock({ nBaseX + np[0], nBaseY + np[1], nBaseZ + np[2] });
                if (!nb) continue;
                const ResolvedBlockVisual& nVis = ResolveBlockVisualRef(*nb, registry, modelCache, visualCache, scratchVis);
                opaqueGrid[PaddedIndex(dp[0], dp[1], dp[2])] = nb->footprint.IsUnit()
                    ? RotateFaceMaskToWorld(nVis.localOpaqueFaceMask, nb->facing, nb->quarterTurn)
                    : 0u;
            }
        }
    }

    for (const auto& entry : activeBlocks) {
        const VoxelCoord& coord = entry.coord;
        const VoxelBlock* block = entry.block;
        const ResolvedBlockVisual& vis = ResolveBlockVisualRef(*block, registry, modelCache, visualCache, scratchVis);
        if ((vis.isEmissive && vis.light.intensity > 1e-4f && vis.light.range > 1e-4f) ||
            (vis.model && !vis.model->localLights.empty() && vis.light.intensity > 1e-4f && vis.light.range > 1e-4f)) {
            ++outData.lightSourceCount;
        }
        const bool isUnit = block->footprint.IsUnit();
        const VoxelBounds occBounds = isUnit ? VoxelBounds{ coord, coord } : GetBlockOccupiedBounds(*block);
        if (!isUnit) {
            Vec3 bMin{}, bMax{};
            BoundsToWorldAABB(occBounds, s, s * 0.75f, bMin, bMax);
            outData.worldMin.x = (std::min)(outData.worldMin.x, bMin.x);
            outData.worldMin.y = (std::min)(outData.worldMin.y, bMin.y);
            outData.worldMin.z = (std::min)(outData.worldMin.z, bMin.z);
            outData.worldMax.x = (std::max)(outData.worldMax.x, bMax.x);
            outData.worldMax.y = (std::max)(outData.worldMax.y, bMax.y);
            outData.worldMax.z = (std::max)(outData.worldMax.z, bMax.z);
        }
        const uint8_t visibleWorldMask = isUnit
            ? ComputeVisibleWorldFaceMaskFromGrid(entry.lx, entry.ly, entry.lz, opaqueGrid)
            : kAllVoxelFacesMask;

        if (block->hasOrientation && visibleWorldMask != 0) {
            AppendOrientationArrow(orientationAcc, outData.orientationMeshes, coord, block->footprint, block->facing, block->quarterTurn, s);
        }
        if (vis.isOpaqueSolidCube) {
            if (visibleWorldMask != 0) {
                if (vis.isEmissive) {
                    EmitSolidCube(emissiveSolidAcc, outData.emissiveSolidMeshes, coord, occBounds, s, visibleWorldMask, vis.solidColor);
                }
                else {
                    EmitSolidCube(solidAcc, outData.solidMeshes, coord, occBounds, s, visibleWorldMask, vis.solidColor);
                }
            }
        }
        else if (vis.model) {
            EmitModelOrUserVoxel(coord, *block, vis, visibleWorldMask, s, invS,
                userVoxelAcc, outData.userVoxelMeshes, outData.userVoxelInstances,
                emissiveUserVoxelAcc, outData.emissiveUserVoxelMeshes, outData.emissiveUserVoxelInstances,
                outData);
        }
    }

    auto sortInstances = [](std::vector<ChunkUserVoxelInstance>& list) {
        if (list.size() > 1) {
            std::sort(list.begin(), list.end(),
                [](const ChunkUserVoxelInstance& a, const ChunkUserVoxelInstance& b) {
                    if (a.model.get() != b.model.get()) return a.model.get() < b.model.get();
                    if (a.emissiveMeshesOnly != b.emissiveMeshesOnly) return a.emissiveMeshesOnly < b.emissiveMeshesOnly;
                    return a.visibleLocalFaceMask < b.visibleLocalFaceMask;
                });
        }
    };
    sortInstances(outData.userVoxelInstances);
    sortInstances(outData.emissiveUserVoxelInstances);

    solidAcc.FlushTo(outData.solidMeshes);
    userVoxelAcc.FlushTo(outData.userVoxelMeshes);
    emissiveSolidAcc.FlushTo(outData.emissiveSolidMeshes);
    emissiveUserVoxelAcc.FlushTo(outData.emissiveUserVoxelMeshes);
    orientationAcc.FlushTo(outData.orientationMeshes);
    return true;
}

} // namespace VoxelChunkMeshBuilder
} // namespace Core3D
