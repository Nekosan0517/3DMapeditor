#pragma once

#include "DxLib.h"
#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Core3D {

enum class LightingDisplayMode : uint8_t {
    EmissiveOnly = 0, // Lightweight: emissive blocks/cells stay bright, no surrounding light emission.
    FullLighting = 1, // Baked editor lighting: emissive blocks/cells illuminate nearby geometry.
};

struct ChunkLightSource {
    VECTOR worldPos{};
    ColorRGB color{ 255, 235, 190 };
    float intensity = 1.2f;
    float worldRange = 6.0f;

    bool operator==(const ChunkLightSource& o) const noexcept {
        return worldPos.x == o.worldPos.x &&
               worldPos.y == o.worldPos.y &&
               worldPos.z == o.worldPos.z &&
               color == o.color &&
               intensity == o.intensity &&
               worldRange == o.worldRange;
    }
};

struct ChunkBuildLightingParams {
    bool bakeLighting = false;
    float ambientBrightness = 1.0f;
    const std::vector<ChunkLightSource>* affectingLights = nullptr;
};

using ChunkLightMap = std::unordered_map<VoxelChunkCoord, std::vector<ChunkLightSource>, VoxelChunkCoordHash>;

// Lightweight CPU vertex-color light baker for editor voxel chunks (no GPU point-light limit).
namespace VoxelLightBaker {

void CollectChunkLights(
    const VoxelChunkCoord& chunkCoord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    std::vector<ChunkLightSource>& outLights);

void GatherLightsAffectingChunk(
    const VECTOR& chunkMin,
    const VECTOR& chunkMax,
    const ChunkLightMap& allChunkLights,
    std::vector<ChunkLightSource>& outAffecting);

void CollectAffectedChunks(
    const std::vector<ChunkLightSource>& oldLights,
    const std::vector<ChunkLightSource>& newLights,
    const VoxelMap& map,
    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks);

void BakeVertices(
    std::vector<VERTEX3D>& vertices,
    const ChunkBuildLightingParams& params);

} // namespace VoxelLightBaker

} // namespace Core3D
