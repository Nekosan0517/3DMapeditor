#pragma once

#include "core3d/VoxelTypes.h"

namespace Core3D {

// Stateless 3D renderer for active-layer and multi-step Fill editing grids.
class VoxelGridRenderer {
public:
    static void DrawGrid(int activeLayerY, float voxelSize, int gridHalfExtent);
    static void DrawFillOriginGrid(const VoxelCoord& origin, float voxelSize, int gridHalfExtent);
    static void DrawFillVerticalGrid(
        const VoxelCoord& origin,
        const VoxelCoord& planeEnd,
        int currentY,
        bool useXYPlane,
        float voxelSize,
        int gridHalfExtent);
};

} // namespace Core3D
