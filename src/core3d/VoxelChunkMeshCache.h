#pragma once

#include "DxLib.h"
#include "core3d/BlockRegistry.h"
#include "core3d/GpuMeshBuffer.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelMap.h"
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace Core3D {

struct VoxelRenderStats {
    size_t totalChunks = 0;
    size_t visibleChunks = 0;
    size_t drawnTriangles = 0;
    size_t drawCalls = 0;
    size_t totalLights = 0;
    size_t activeLights = 0;
};

struct ChunkLightSource {
    VECTOR worldPos{};
    ColorRGB color{ 255, 235, 190 };
    float intensity = 1.2f;
    float worldRange = 6.0f;
};

struct ChunkModelInstance {
    std::shared_ptr<const ModelData3D> model;
    MATRIX world{};
};

struct ChunkUserVoxelInstance {
    std::shared_ptr<const ModelData3D> model;
    MATRIX world{};
    uint8_t visibleLocalFaceMask = 0x3Fu;
};

struct ChunkRenderData {
    VECTOR worldMin{};
    VECTOR worldMax{};
    std::vector<GpuMeshBuffer> solidMeshes;
    std::vector<GpuMeshBuffer> userVoxelMeshes;
    std::vector<ChunkUserVoxelInstance> userVoxelInstances;
    std::vector<GpuMeshBuffer> emissiveSolidMeshes;
    std::vector<GpuMeshBuffer> emissiveUserVoxelMeshes;
    std::vector<ChunkUserVoxelInstance> emissiveUserVoxelInstances;
    std::vector<GpuMeshBuffer> orientationMeshes;
    std::vector<ChunkModelInstance> externalModels;
    std::vector<ChunkLightSource> lightSources;
};

// Caches face-culled, GPU-resident chunk meshes and frustum-culls per 16x16x16 chunk.
class VoxelChunkRenderCache {
public:
    VoxelChunkRenderCache() = default;
    ~VoxelChunkRenderCache();
    VoxelChunkRenderCache(const VoxelChunkRenderCache&) = delete;
    VoxelChunkRenderCache& operator=(const VoxelChunkRenderCache&) = delete;

    // Synchronizes GPU chunk meshes with dirty chunks or registry/model/reset version changes.
    size_t Sync(VoxelMap& map, const BlockRegistry& registry, ModelCache& modelCache);

    // Draws all frustum-visible chunks and collects per-frame render statistics.
    void Draw(
        int solidGraphHandle,
        bool showOrientationIndicators,
        VoxelRenderStats& outStats) const;

    // Collects up to maxCount point lights nearest to focusPos; returns total light count across all chunks.
    size_t CollectNearestLights(
        const VECTOR& focusPos,
        size_t maxCount,
        std::vector<ChunkLightSource>& outLights) const;

    void Release();

private:
    void RebuildChunk(
        const VoxelChunkCoord& chunkCoord,
        const VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache);

    std::unordered_map<VoxelChunkCoord, ChunkRenderData, VoxelChunkCoordHash> m_chunks;
    bool m_initialized = false;
    uint64_t m_lastResetVersion = 0;
    uint64_t m_lastRegistryVersion = 0;
    uint64_t m_lastModelCacheVersion = 0;
};

} // namespace Core3D
