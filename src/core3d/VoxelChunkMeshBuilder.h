#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelChunkMeshCache.h"
#include "core3d/VoxelMap.h"

namespace Core3D {

namespace VoxelChunkMeshBuilder {

// Builds GPU-resident face-culled solid meshes, baked UserVoxel meshes, and model/orientation lists for one chunk.
bool BuildChunk(
    const VoxelChunkCoord& chunkCoord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    const ChunkBuildLightingParams& lighting,
    ChunkRenderData& outData);

} // namespace VoxelChunkMeshBuilder

} // namespace Core3D

