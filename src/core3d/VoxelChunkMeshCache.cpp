#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelChunkMeshCache.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/ModelRenderer.h"
#include "core3d/VoxelChunkMeshBuilder.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <unordered_set>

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

void DrawUserVoxelInstances(
    const std::vector<ChunkUserVoxelInstance>& instances,
    bool& worldTransformDirty,
    VoxelRenderStats& outStats) {

    for (const auto& inst : instances) {
        if (!inst.model) {
            continue;
        }
        const MATRIX dxWorld = ToDxMat(inst.world);
        SetTransformToWorld(&dxWorld);
        worldTransformDirty = true;
        const ModelDrawStats drawn = ModelRenderer::DrawWithFaceMask(
            *inst.model, inst.visibleLocalFaceMask, DX_NONE_GRAPH, FALSE, inst.emissiveMeshesOnly);
        outStats.drawnTriangles += drawn.triangles;
        outStats.drawCalls += drawn.drawCalls;
    }
}

} // namespace

VoxelChunkRenderCache::~VoxelChunkRenderCache() {
    Release();
}

void VoxelChunkRenderCache::Release() {
    m_chunks.clear();
    m_lightGrid.Clear();
    m_visibleScratch.clear();
    m_visibleScratch.shrink_to_fit();
    m_totalLights = 0;
    m_initialized = false;
}

size_t VoxelChunkRenderCache::Sync(
    VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    LightingDisplayMode lightingMode,
    float ambientBrightness) {

    const uint64_t resetVer = map.GetResetVersion();
    const uint64_t regVer = registry.GetVersion();
    const uint64_t modelVer = modelCache.GetVersion();
    const bool bakedAmbientChanged =
        (lightingMode == LightingDisplayMode::FullLighting) &&
        (std::abs(ambientBrightness - m_lastBakedAmbient) > 0.004f);

    const bool computePropagation = (lightingMode == LightingDisplayMode::FullLighting);
    const bool versionOrModeChanged =
        !m_initialized ||
        resetVer != m_lastResetVersion ||
        regVer != m_lastRegistryVersion ||
        modelVer != m_lastModelCacheVersion ||
        lightingMode != m_lastLightingMode;
    const bool needFullRebuild = versionOrModeChanged || bakedAmbientChanged;

    size_t rebuilt = 0;

    if (needFullRebuild) {
        const auto consumedDirty = map.ConsumeDirtyChunks();
        m_chunks.clear();
        m_totalLights = 0;
        if (computePropagation) {
            if (versionOrModeChanged || !consumedDirty.empty()) {
                m_lightGrid.Build(map, registry, modelCache, true);
            }
            m_totalLights = m_lightGrid.GetSourceCount();
        }
        else if (versionOrModeChanged) {
            m_lightGrid.Clear();
        }

        for (const auto& [cc, occ] : map.GetChunkOccupancyMap()) {
            if (occ.count > 0) {
                RebuildChunk(cc, map, registry, modelCache, lightingMode, ambientBrightness);
                ++rebuilt;
            }
        }
        if (!computePropagation) {
            size_t totalLights = 0;
            for (const auto& [_, data] : m_chunks) totalLights += data.lightSourceCount;
            m_totalLights = totalLights;
        }

        m_initialized = true;
        m_lastResetVersion = resetVer;
        m_lastRegistryVersion = regVer;
        m_lastModelCacheVersion = modelVer;
        m_lastLightingMode = lightingMode;
        m_lastBakedAmbient = ambientBrightness;
        return rebuilt;
    }

    auto toRebuild = map.ConsumeDirtyChunks();
    if (toRebuild.empty()) {
        return 0;
    }

    if (computePropagation) {
        if (m_lightGrid.GetSourceCount() > 0 ||
            VoxelLightGrid::HasAnyLightSourceInChunks(toRebuild, map, registry, modelCache)) {
            VoxelLightGrid nextGrid;
            nextGrid.Build(map, registry, modelCache, true);
            nextGrid.CollectChangedChunks(m_lightGrid, map, toRebuild);
            m_lightGrid = std::move(nextGrid);
            m_totalLights = m_lightGrid.GetSourceCount();
        }
    }

    for (const auto& cc : toRebuild) {
        if (!computePropagation) {
            if (auto it = m_chunks.find(cc); it != m_chunks.end()) {
                m_totalLights = (m_totalLights >= it->second.lightSourceCount)
                    ? (m_totalLights - it->second.lightSourceCount)
                    : 0;
            }
        }
        RebuildChunk(cc, map, registry, modelCache, lightingMode, ambientBrightness);
        if (!computePropagation) {
            if (auto it = m_chunks.find(cc); it != m_chunks.end()) {
                m_totalLights += it->second.lightSourceCount;
            }
        }
        ++rebuilt;
    }
    return rebuilt;
}

void VoxelChunkRenderCache::RebuildChunk(
    const VoxelChunkCoord& chunkCoord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    LightingDisplayMode lightingMode,
    float ambientBrightness) {

    // Free old GPU buffers before allocating replacements to halve peak RAM/VRAM usage.
    auto existingIt = m_chunks.find(chunkCoord);
    if (existingIt != m_chunks.end()) {
        existingIt->second = ChunkRenderData{};
    }

    ChunkBuildLightingParams lighting{};
    if (lightingMode == LightingDisplayMode::FullLighting) {
        lighting.bakeLighting = true;
        lighting.ambientBrightness = ambientBrightness;
        lighting.voxelSize = map.GetVoxelSize();
        lighting.lightGrid = &m_lightGrid;
    }

    ChunkRenderData data;
    if (!VoxelChunkMeshBuilder::BuildChunk(chunkCoord, map, registry, modelCache, lighting, data)) {
        if (existingIt != m_chunks.end()) {
            m_chunks.erase(existingIt);
        }
        return;
    }
    if (existingIt != m_chunks.end()) {
        existingIt->second = std::move(data);
    }
    else {
        m_chunks.emplace(chunkCoord, std::move(data));
    }
}

void VoxelChunkRenderCache::Draw(
    const Camera3D& camera,
    int solidGraphHandle,
    bool showOrientationIndicators,
    LightingDisplayMode lightingMode,
    VoxelRenderStats& outStats,
    bool forceAllEmissive) const {

    outStats.totalChunks = m_chunks.size();
    outStats.visibleChunks = 0;
    outStats.drawnTriangles = 0;
    outStats.drawCalls = 0;
    outStats.totalLights = m_totalLights;
    outStats.activeLights = (lightingMode == LightingDisplayMode::FullLighting) ? m_totalLights : 0;

    m_visibleScratch.clear();
    if (m_visibleScratch.capacity() < m_chunks.size()) {
        m_visibleScratch.reserve(m_chunks.size());
    }

    const FrustumPlanes frustum = camera.GetFrustumPlanes();
    for (const auto& [cc, chunk] : m_chunks) {
        if (!frustum.IntersectsAabb(chunk.worldMin, chunk.worldMax)) {
            continue;
        }
        m_visibleScratch.push_back(&chunk);
    }

    outStats.visibleChunks = m_visibleScratch.size();
    const bool bakedUnlitPass = forceAllEmissive || (lightingMode == LightingDisplayMode::FullLighting);

    {
        std::optional<ScopedLighting> bakedGuard;
        if (bakedUnlitPass) {
            bakedGuard.emplace(false);
        }
        for (const ChunkRenderData* chunk : m_visibleScratch) {
            DrawSubMeshList(chunk->solidMeshes, solidGraphHandle, outStats);
            DrawSubMeshList(chunk->userVoxelMeshes, DX_NONE_GRAPH, outStats);
        }
    }

    bool worldTransformDirty = false;
    for (const ChunkRenderData* chunk : m_visibleScratch) {
        for (const auto& inst : chunk->externalModels) {
            if (!inst.model) continue;
            const MATRIX w = ToDxMat(inst.world);
            SetTransformToWorld(&w);
            worldTransformDirty = true;
            const ModelDrawStats drawn = ModelRenderer::Draw(*inst.model);
            outStats.drawnTriangles += drawn.triangles;
            outStats.drawCalls += drawn.drawCalls;
        }
    }

    for (const ChunkRenderData* chunk : m_visibleScratch) {
        DrawUserVoxelInstances(chunk->userVoxelInstances, worldTransformDirty, outStats);
    }

    // Emissive blocks and sub-voxel cells are always drawn unlit so they stay bright.
    {
        std::optional<ScopedLighting> emissiveGuard;
        for (const ChunkRenderData* chunk : m_visibleScratch) {
            if (chunk->emissiveSolidMeshes.empty() &&
                chunk->emissiveUserVoxelMeshes.empty() &&
                chunk->emissiveUserVoxelInstances.empty()) {
                continue;
            }
            if (!emissiveGuard) {
                if (worldTransformDirty) {
                    MATRIX ident = MGetIdent();
                    SetTransformToWorld(&ident);
                    worldTransformDirty = false;
                }
                emissiveGuard.emplace(false);
            }
            DrawSubMeshList(chunk->emissiveSolidMeshes, solidGraphHandle, outStats);
            DrawSubMeshList(chunk->emissiveUserVoxelMeshes, DX_NONE_GRAPH, outStats);
        }
        if (emissiveGuard) {
            for (const ChunkRenderData* chunk : m_visibleScratch) {
                DrawUserVoxelInstances(chunk->emissiveUserVoxelInstances, worldTransformDirty, outStats);
            }
        }
    }

    if (worldTransformDirty) {
        MATRIX ident = MGetIdent();
        SetTransformToWorld(&ident);
    }

    if (showOrientationIndicators) {
        std::optional<ScopedLighting> lightingGuard;
        std::optional<ScopedBackCulling> cullingGuard;
        for (const ChunkRenderData* chunk : m_visibleScratch) {
            if (chunk->orientationMeshes.empty()) continue;
            if (!lightingGuard) {
                lightingGuard.emplace(false);
                cullingGuard.emplace(false);
            }
            DrawSubMeshList(chunk->orientationMeshes, DX_NONE_GRAPH, outStats);
        }
    }
}

} // namespace Core3D
