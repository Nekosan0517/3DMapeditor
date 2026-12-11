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
        SetTransformToWorld(&inst.world);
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
    m_chunkLights.clear();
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

    const bool needFullRebuild =
        !m_initialized ||
        resetVer != m_lastResetVersion ||
        regVer != m_lastRegistryVersion ||
        modelVer != m_lastModelCacheVersion ||
        lightingMode != m_lastLightingMode ||
        bakedAmbientChanged;

    std::vector<ChunkLightSource> affectingScratch;
    size_t rebuilt = 0;

    if (needFullRebuild) {
        m_chunks.clear();
        m_chunkLights.clear();
        m_totalLights = 0;
        map.ConsumeDirtyChunks();

        std::vector<ChunkLightSource> chunkLights;
        for (const auto& [cc, occ] : map.GetChunkOccupancyMap()) {
            if (occ.count == 0) continue;
            VoxelLightBaker::CollectChunkLights(cc, map, registry, modelCache, chunkLights);
            if (!chunkLights.empty()) {
                m_totalLights += chunkLights.size();
                m_chunkLights.emplace(cc, std::move(chunkLights));
                chunkLights.clear();
            }
        }

        for (const auto& [cc, occ] : map.GetChunkOccupancyMap()) {
            if (occ.count > 0) {
                RebuildChunk(cc, map, registry, modelCache, lightingMode, ambientBrightness, affectingScratch);
                ++rebuilt;
            }
        }

        m_initialized = true;
        m_lastResetVersion = resetVer;
        m_lastRegistryVersion = regVer;
        m_lastModelCacheVersion = modelVer;
        m_lastLightingMode = lightingMode;
        m_lastBakedAmbient = ambientBrightness;
        return rebuilt;
    }

    const auto dirty = map.ConsumeDirtyChunks();
    if (dirty.empty()) {
        return 0;
    }

    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash> toRebuild(dirty.begin(), dirty.end());
    std::vector<ChunkLightSource> newLights;
    std::vector<ChunkLightSource> oldLights;

    for (const auto& cc : dirty) {
        oldLights.clear();
        if (auto it = m_chunkLights.find(cc); it != m_chunkLights.end()) {
            oldLights = std::move(it->second);
            m_totalLights -= oldLights.size();
            m_chunkLights.erase(it);
        }

        VoxelLightBaker::CollectChunkLights(cc, map, registry, modelCache, newLights);
        if (!newLights.empty()) {
            m_totalLights += newLights.size();
            m_chunkLights.emplace(cc, newLights);
        }

        if (lightingMode == LightingDisplayMode::FullLighting && oldLights != newLights) {
            VoxelLightBaker::CollectAffectedChunks(oldLights, newLights, map, toRebuild);
        }
    }

    for (const auto& cc : toRebuild) {
        RebuildChunk(cc, map, registry, modelCache, lightingMode, ambientBrightness, affectingScratch);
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
    float ambientBrightness,
    std::vector<ChunkLightSource>& affectingScratch) {

    // Free old GPU buffers before allocating replacements to halve peak RAM/VRAM usage.
    m_chunks.erase(chunkCoord);

    ChunkBuildLightingParams lighting{};
    if (lightingMode == LightingDisplayMode::FullLighting) {
        const float s = map.GetVoxelSize();
        const VECTOR cMin = VGet(
            (static_cast<float>(chunkCoord.cx * VoxelMap::CHUNK_SIZE) - 0.75f) * s,
            (static_cast<float>(chunkCoord.cy * VoxelMap::CHUNK_SIZE) - 0.75f) * s,
            (static_cast<float>(chunkCoord.cz * VoxelMap::CHUNK_SIZE) - 0.75f) * s);
        const VECTOR cMax = VGet(
            (static_cast<float>((chunkCoord.cx + 1) * VoxelMap::CHUNK_SIZE) + 0.25f) * s,
            (static_cast<float>((chunkCoord.cy + 1) * VoxelMap::CHUNK_SIZE) + 0.25f) * s,
            (static_cast<float>((chunkCoord.cz + 1) * VoxelMap::CHUNK_SIZE) + 0.25f) * s);
        VoxelLightBaker::GatherLightsAffectingChunk(cMin, cMax, m_chunkLights, affectingScratch);
        lighting.bakeLighting = true;
        lighting.ambientBrightness = ambientBrightness;
        lighting.affectingLights = &affectingScratch;
    }

    ChunkRenderData data;
    if (!VoxelChunkMeshBuilder::BuildChunk(chunkCoord, map, registry, modelCache, lighting, data)) {
        return;
    }
    m_chunks[chunkCoord] = std::move(data);
}

void VoxelChunkRenderCache::Draw(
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

    for (const auto& [cc, chunk] : m_chunks) {
        if (CheckCameraViewClip_Box(chunk.worldMin, chunk.worldMax) == TRUE) {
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

    for (const ChunkRenderData* chunk : m_visibleScratch) {
        for (const auto& inst : chunk->externalModels) {
            if (!inst.model) continue;
            const ModelDrawStats drawn = ModelRenderer::DrawTransformed(*inst.model, inst.world);
            outStats.drawnTriangles += drawn.triangles;
            outStats.drawCalls += drawn.drawCalls;
        }
    }

    bool worldTransformDirty = false;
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
