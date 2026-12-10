#pragma once

#include "core3d/VoxelBounds.h"
#include "core3d/VoxelTypes.h"

namespace Core3D {

struct VoxelGridOptions {
    int gridHalfExtent = 16;
    bool showGrid = true;
};

// Stateless 3D renderer for active-layer, bounded block-editor, and multi-step Fill editing grids.
class VoxelGridRenderer {
public:
    static void DrawGrid(int activeLayerY, float voxelSize, int gridHalfExtent);
    static void DrawBoundedGrid(const VoxelBounds& bounds, int activeLayerY, float voxelSize, bool drawGridPlane);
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
