#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelChunkMeshCache.h"

#include "core3d/VoxelChunkMeshBuilder.h"

namespace Core3D {

GpuSubMesh::~GpuSubMesh() {
    Release();
}

GpuSubMesh::GpuSubMesh(GpuSubMesh&& other) noexcept
    : vertexBufHandle(other.vertexBufHandle),
      indexBufHandle(other.indexBufHandle),
      vertexCount(other.vertexCount),
      triangleCount(other.triangleCount) {
    other.vertexBufHandle = -1;
    other.indexBufHandle = -1;
    other.vertexCount = 0;
    other.triangleCount = 0;
}

GpuSubMesh& GpuSubMesh::operator=(GpuSubMesh&& other) noexcept {
    if (this != &other) {
        Release();
        vertexBufHandle = other.vertexBufHandle;
        indexBufHandle = other.indexBufHandle;
        vertexCount = other.vertexCount;
        triangleCount = other.triangleCount;
        other.vertexBufHandle = -1;
        other.indexBufHandle = -1;
        other.vertexCount = 0;
        other.triangleCount = 0;
    }
    return *this;
}

void GpuSubMesh::Release() {
    if (DxLib_IsInit() == TRUE) {
        if (vertexBufHandle != -1) {
            DeleteVertexBuffer(vertexBufHandle);
        }
        if (indexBufHandle != -1) {
            DeleteIndexBuffer(indexBufHandle);
        }
    }
    vertexBufHandle = -1;
    indexBufHandle = -1;
    vertexCount = 0;
    triangleCount = 0;
}

bool GpuSubMesh::Upload(const std::vector<VERTEX3D>& vertices, const std::vector<unsigned short>& indices) {
    Release();
    if (vertices.empty() || indices.size() < 3) {
        return false;
    }

    const int vNum = static_cast<int>(vertices.size());
    const int iNum = static_cast<int>(indices.size());
    vertexBufHandle = CreateVertexBuffer(vNum, DX_VERTEX_TYPE_NORMAL_3D);
    indexBufHandle = CreateIndexBuffer(iNum, DX_INDEX_TYPE_16BIT);
    if (vertexBufHandle == -1 || indexBufHandle == -1) {
        Release();
        return false;
    }

    SetVertexBufferData(0, vertices.data(), vNum, vertexBufHandle);
    SetIndexBufferData(0, indices.data(), iNum, indexBufHandle);
    vertexCount = vNum;
    triangleCount = iNum / 3;
    return true;
}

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
        for (const auto& sub : chunk->solidMeshes) {
            if (!sub.IsValid()) {
                continue;
            }
            DrawPolygonIndexed3D_UseVertexBuffer(
                sub.vertexBufHandle,
                sub.indexBufHandle,
                solidGraphHandle,
                FALSE);
            outStats.drawnTriangles += static_cast<size_t>(sub.triangleCount);
            ++outStats.drawCalls;
        }

        for (const auto& sub : chunk->userVoxelMeshes) {
            if (!sub.IsValid()) {
                continue;
            }
            DrawPolygonIndexed3D_UseVertexBuffer(
                sub.vertexBufHandle,
                sub.indexBufHandle,
                DX_NONE_GRAPH,
                FALSE);
            outStats.drawnTriangles += static_cast<size_t>(sub.triangleCount);
            ++outStats.drawCalls;
        }

        for (const auto& inst : chunk->externalModels) {
            if (!inst.model) {
                continue;
            }
            ModelLoader::DrawTransformed(*inst.model, inst.world);
            outStats.drawnTriangles += inst.model->totalTriangles;
            outStats.drawCalls += inst.model->meshes.size();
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
            outStats.drawnTriangles += ModelLoader::DrawWithFaceMask(
                *inst.model,
                inst.visibleLocalFaceMask,
                inst.drawInterior,
                outStats.drawCalls,
                DX_NONE_GRAPH,
                FALSE);
        }
    }
    if (worldTransformDirty) {
        MATRIX ident = MGetIdent();
        SetTransformToWorld(&ident);
    }

    if (showOrientationIndicators) {
        bool toggledState = false;
        for (const ChunkRenderData* chunk : visible) {
            if (chunk->orientationMeshes.empty()) {
                continue;
            }
            if (!toggledState) {
                SetUseLighting(FALSE);
                SetUseBackCulling(FALSE);
                toggledState = true;
            }
            for (const auto& sub : chunk->orientationMeshes) {
                if (!sub.IsValid()) {
                    continue;
                }
                DrawPolygonIndexed3D_UseVertexBuffer(
                    sub.vertexBufHandle,
                    sub.indexBufHandle,
                    DX_NONE_GRAPH,
                    FALSE);
                outStats.drawnTriangles += static_cast<size_t>(sub.triangleCount);
                ++outStats.drawCalls;
            }
        }
        if (toggledState) {
            SetUseBackCulling(TRUE);
            SetUseLighting(TRUE);
        }
    }
}

} // namespace Core3D
