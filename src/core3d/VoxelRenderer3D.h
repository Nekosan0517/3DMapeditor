#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelSelection.h"
#include <vector>

namespace Core3D {

struct VoxelRenderOptions {
    int gridHalfExtent = 16;
    bool showGrid = true;
    bool showWireframe = true;
    bool showOrientationIndicators = true;
};

enum class HoverPreviewMode {
    Normal,
    Delete,
    Select,
};

// Stateless 3D renderer for voxel maps, edit grids, orientation arrows, and hover previews.
class VoxelRenderer3D {
public:
    static void Begin3DPass();
    static void End3DPass();
    static void Shutdown();

    static void DrawGrid(int activeLayerY, float voxelSize, const VoxelRenderOptions& options);
    static void DrawFillOriginGrid(const VoxelCoord& origin, float voxelSize, const VoxelRenderOptions& options);
    static void DrawFillVerticalGrid(
        const VoxelCoord& origin,
        const VoxelCoord& planeEnd,
        int currentY,
        bool useXYPlane,
        float voxelSize,
        const VoxelRenderOptions& options);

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
        HoverPreviewMode mode = HoverPreviewMode::Normal);

    static void DrawSelectedHighlight(const VoxelCoord& coord, float voxelSize);

    static void DrawSelectedBlocks(const std::vector<VoxelCoord>& coords, float voxelSize);

    static void DrawBoundsBox(
        const VoxelBounds& bounds,
        float voxelSize,
        unsigned int edgeColor,
        bool drawFillOverlay = false);

    static void DrawGhostBlocks(
        const std::vector<VoxelBlock>& blocks,
        const BlockRegistry& registry,
        float voxelSize,
        bool isPastePreview);

private:
    static void DrawOrientationIndicator(
        const VoxelCoord& coord,
        BlockFacing facing,
        BlockQuarterTurn quarterTurn,
        float voxelSize,
        unsigned int arrowColor);
};

} // namespace Core3D
