#pragma once

#include "core3d/Math3D.h"
#include "core3d/VoxelLightGrid.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <vector>

namespace Core3D {

enum class LightingDisplayMode : uint8_t {
    EmissiveOnly = 0, // Lightweight: emissive blocks/cells stay bright, no surrounding light emission.
    FullLighting = 1, // Baked editor lighting: emissive blocks/cells illuminate nearby geometry.
};

struct ChunkBuildLightingParams {
    bool bakeLighting = false;
    float ambientBrightness = 1.0f;
    float voxelSize = 1.0f;
    const VoxelLightGrid* lightGrid = nullptr;
};

// CPU vertex-color light baker sampling VoxelLightGrid with occlusion-aware smooth corner interpolation.
namespace VoxelLightBaker {

void BakeBlockVertices(
    std::vector<Vertex3D>& vertices,
    size_t startIndex,
    const VoxelCoord& blockCoord,
    const ChunkBuildLightingParams& params);

// Fast path for a 4-vertex solid cube face with known worldFace index (avoids DominantWorldFace/bilerp).
void BakeSolidCubeFace(
    std::vector<Vertex3D>& vertices,
    size_t startIndex,
    const VoxelCoord& blockCoord,
    int worldFace,
    const ChunkBuildLightingParams& params);

} // namespace VoxelLightBaker

} // namespace Core3D
