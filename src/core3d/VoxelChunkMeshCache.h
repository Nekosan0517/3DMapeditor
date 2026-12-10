#pragma once

#include "DxLib.h"
#include "core3d/BlockRegistry.h"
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
    size_t rebuiltChunksThisFrame = 0;
    size_t drawnTriangles = 0;
    size_t drawCalls = 0;
};

struct GpuSubMesh {
    int vertexBufHandle = -1;
    int indexBufHandle = -1;
    int vertexCount = 0;
    int triangleCount = 0;

    GpuSubMesh() = default;
    ~GpuSubMesh();
    GpuSubMesh(const GpuSubMesh&) = delete;
    GpuSubMesh& operator=(const GpuSubMesh&) = delete;
    GpuSubMesh(GpuSubMesh&& other) noexcept;
    GpuSubMesh& operator=(GpuSubMesh&& other) noexcept;

    void Release();
    bool Upload(const std::vector<VERTEX3D>& vertices, const std::vector<unsigned short>& indices);
    bool IsValid() const { return vertexBufHandle != -1 && indexBufHandle != -1 && triangleCount > 0; }
};

struct ChunkModelInstance {
    std::shared_ptr<const ModelData3D> model;
    MATRIX world{};
};

struct ChunkUserVoxelInstance {
    std::shared_ptr<const ModelData3D> model;
    MATRIX world{};
    uint8_t visibleLocalFaceMask = 0x3Fu;
    bool drawInterior = true;
};

struct ChunkRenderData {
    VECTOR worldMin{};
    VECTOR worldMax{};
    std::vector<GpuSubMesh> solidMeshes;
    std::vector<GpuSubMesh> userVoxelMeshes;
    std::vector<ChunkUserVoxelInstance> userVoxelInstances;
    std::vector<GpuSubMesh> orientationMeshes;
    std::vector<ChunkModelInstance> externalModels;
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
