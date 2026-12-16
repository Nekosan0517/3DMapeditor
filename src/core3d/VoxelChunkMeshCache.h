#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/GpuMeshBuffer.h"
#include "core3d/Math3D.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelLightBaker.h"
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

struct ChunkModelInstance {
    std::shared_ptr<const ModelData3D> model;
    Mat4 world = Mat4Identity();
};

struct ChunkUserVoxelInstance {
    std::shared_ptr<const ModelData3D> model;
    Mat4 world = Mat4Identity();
    uint8_t visibleLocalFaceMask = 0x3Fu;
    bool emissiveMeshesOnly = false;
};

struct ChunkRenderData {
    Vec3 worldMin{};
    Vec3 worldMax{};
    std::vector<GpuMeshBuffer> solidMeshes;
    std::vector<GpuMeshBuffer> userVoxelMeshes;
    std::vector<ChunkUserVoxelInstance> userVoxelInstances;
    std::vector<GpuMeshBuffer> emissiveSolidMeshes;
    std::vector<GpuMeshBuffer> emissiveUserVoxelMeshes;
    std::vector<ChunkUserVoxelInstance> emissiveUserVoxelInstances;
    std::vector<GpuMeshBuffer> orientationMeshes;
    std::vector<ChunkModelInstance> externalModels;
    size_t lightSourceCount = 0;
};

// Caches face-culled, GPU-resident chunk meshes and frustum-culls per 16x16x16 chunk.
class VoxelChunkRenderCache {
public:
    VoxelChunkRenderCache() = default;
    ~VoxelChunkRenderCache();
    VoxelChunkRenderCache(const VoxelChunkRenderCache&) = delete;
    VoxelChunkRenderCache& operator=(const VoxelChunkRenderCache&) = delete;

    // Synchronizes GPU chunk meshes with dirty chunks or registry/model/lighting version changes.
    size_t Sync(
        VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache,
        LightingDisplayMode lightingMode,
        float ambientBrightness);

    // Draws all frustum-visible chunks and collects per-frame render statistics.
    void Draw(
        const Camera3D& camera,
        int solidGraphHandle,
        bool showOrientationIndicators,
        LightingDisplayMode lightingMode,
        VoxelRenderStats& outStats,
        bool forceAllEmissive = false) const;

    size_t GetTotalLightCount() const noexcept { return m_totalLights; }

    void Release();

private:
    void RebuildChunk(
        const VoxelChunkCoord& chunkCoord,
        const VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache,
        LightingDisplayMode lightingMode,
        float ambientBrightness);

    std::unordered_map<VoxelChunkCoord, ChunkRenderData, VoxelChunkCoordHash> m_chunks;
    VoxelLightGrid m_lightGrid;
    size_t m_totalLights = 0;
    mutable std::vector<const ChunkRenderData*> m_visibleScratch;
    bool m_initialized = false;
    uint64_t m_lastResetVersion = 0;
    uint64_t m_lastRegistryVersion = 0;
    uint64_t m_lastModelCacheVersion = 0;
    LightingDisplayMode m_lastLightingMode = LightingDisplayMode::EmissiveOnly;
    float m_lastBakedAmbient = 1.0f;
};

} // namespace Core3D
