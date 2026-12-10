#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelChunkMeshCache.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/ModelRenderer.h"
#include "core3d/VoxelChunkMeshBuilder.h"
#include <optional>

namespace Core3D {

namespace {

void DrawSubMeshList(
    const std::vector<GpuMeshBuffer>& meshes,
    int graphHandle,
    VoxelRenderStats& outStats) {

    for (const auto& sub : meshes) {
        if (sub.Draw(graphHandle, FALSE)) {
            outStats.drawnTriangles += static_cast<size_t>(sub.GetTriangleCount());
            ++outStats.drawCalls;
        }
    }
}

} // namespace

VoxelChunkRenderCache::~VoxelChunkRenderCache() {
    Release();
}

void VoxelChunkRenderCache::Release() {
    m_chunks.clear();
    m_initialized = false;
}

size_t VoxelChunkRenderCache::Sync(VoxelMap& map, const BlockRegistry& registry, ModelCache& modelCache) {
    const uint64_t resetVer = map.GetResetVersion();
    const uint64_t regVer = registry.GetVersion();
    const uint64_t modelVer = modelCache.GetVersion();

    const bool needFullRebuild =
        !m_initialized ||
        resetVer != m_lastResetVersion ||
        regVer != m_lastRegistryVersion ||
        modelVer != m_lastModelCacheVersion;

    size_t rebuilt = 0;
    if (needFullRebuild) {
        m_chunks.clear();
        map.ConsumeDirtyChunks();
        for (const auto& [cc, occ] : map.GetChunkOccupancyMap()) {
            if (occ.count > 0) {
                RebuildChunk(cc, map, registry, modelCache);
                ++rebuilt;
            }
        }
        m_initialized = true;
        m_lastResetVersion = resetVer;
        m_lastRegistryVersion = regVer;
        m_lastModelCacheVersion = modelVer;
        return rebuilt;
    }

    const auto dirty = map.ConsumeDirtyChunks();
    for (const auto& cc : dirty) {
        RebuildChunk(cc, map, registry, modelCache);
        ++rebuilt;
    }
    return rebuilt;
}

void VoxelChunkRenderCache::RebuildChunk(
    const VoxelChunkCoord& chunkCoord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache) {

    // Free old GPU buffers before allocating replacements to halve peak RAM/VRAM usage.
    m_chunks.erase(chunkCoord);

    ChunkRenderData data;
    if (!VoxelChunkMeshBuilder::BuildChunk(chunkCoord, map, registry, modelCache, data)) {
        return;
    }
    m_chunks[chunkCoord] = std::move(data);
}

void VoxelChunkRenderCache::Draw(
    int solidGraphHandle,
    bool showOrientationIndicators,
    VoxelRenderStats& outStats) const {

    outStats.totalChunks = m_chunks.size();
    outStats.visibleChunks = 0;
    outStats.drawnTriangles = 0;
    outStats.drawCalls = 0;

    std::vector<const ChunkRenderData*> visible;
    visible.reserve(m_chunks.size());

    for (const auto& [cc, chunk] : m_chunks) {
        if (CheckCameraViewClip_Box(chunk.worldMin, chunk.worldMax) == TRUE) {
            continue;
        }
        visible.push_back(&chunk);
    }

    outStats.visibleChunks = visible.size();

    for (const ChunkRenderData* chunk : visible) {
        DrawSubMeshList(chunk->solidMeshes, solidGraphHandle, outStats);
        DrawSubMeshList(chunk->userVoxelMeshes, DX_NONE_GRAPH, outStats);

        for (const auto& inst : chunk->externalModels) {
            if (!inst.model) {
                continue;
            }
            const ModelDrawStats drawn = ModelRenderer::DrawTransformed(*inst.model, inst.world);
            outStats.drawnTriangles += drawn.triangles;
            outStats.drawCalls += drawn.drawCalls;
        }
    }

    bool worldTransformDirty = false;
    for (const ChunkRenderData* chunk : visible) {
        for (const auto& inst : chunk->userVoxelInstances) {
            if (!inst.model) {
                continue;
            }
            SetTransformToWorld(&inst.world);
            worldTransformDirty = true;
            const ModelDrawStats drawn = ModelRenderer::DrawWithFaceMask(
                *inst.model, inst.visibleLocalFaceMask, DX_NONE_GRAPH, FALSE);
            outStats.drawnTriangles += drawn.triangles;
            outStats.drawCalls += drawn.drawCalls;
        }
    }
    if (worldTransformDirty) {
        MATRIX ident = MGetIdent();
        SetTransformToWorld(&ident);
    }

    if (showOrientationIndicators) {
        std::optional<ScopedLighting> lightingGuard;
        std::optional<ScopedBackCulling> cullingGuard;
        for (const ChunkRenderData* chunk : visible) {
            if (chunk->orientationMeshes.empty()) {
                continue;
            }
            if (!lightingGuard) {
                lightingGuard.emplace(false);
                cullingGuard.emplace(false);
            }
            DrawSubMeshList(chunk->orientationMeshes, DX_NONE_GRAPH, outStats);
        }
    }
}

} // namespace Core3D
