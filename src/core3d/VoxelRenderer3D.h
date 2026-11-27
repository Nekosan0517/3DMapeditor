#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelMap.h"

namespace Core3D {

struct VoxelRenderOptions {
    int gridHalfExtent = 16;
    bool showGrid = true;
    bool showWireframe = true;
    bool showOrientationIndicators = true;
};

// Stateless 3D renderer for voxel maps, edit grids, orientation arrows, and hover previews.
class VoxelRenderer3D {
public:
    static void Begin3DPass();
    static void End3DPass();

    static void DrawGrid(int activeLayerY, float voxelSize, const VoxelRenderOptions& options);

    static void DrawVoxelMap(
        const VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache,
        const VoxelRenderOptions& options);

    static void DrawHoverPreview(
        const VoxelCoord& coord,
        BlockFacing facing,
        BlockQuarterTurn quarterTurn,
        bool hasOrientation,
        float voxelSize,
        bool isDeleteMode);

    static void DrawSelectedHighlight(const VoxelCoord& coord, float voxelSize);

private:
    static void DrawOrientationIndicator(
        const VoxelCoord& coord,
        BlockFacing facing,
        BlockQuarterTurn quarterTurn,
        float voxelSize,
        unsigned int arrowColor);
};

} // namespace Core3D
