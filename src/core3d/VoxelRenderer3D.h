#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelChunkMeshCache.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelSelection.h"
#include <unordered_set>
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

// Stateless 3D renderer for voxel passes, blocks, orientation arrows, and hover/selection previews.
class VoxelRenderer3D {
public:
    static void Begin3DPass();
    static void End3DPass();
    static void Shutdown();

    static VoxelRenderStats DrawVoxelMap(
        VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache,
        VoxelChunkRenderCache& chunkCache,
        const VoxelRenderOptions& options);

    static void DrawHoverPreview(
        const VoxelCoord& coord,
        BlockFacing facing,
        BlockQuarterTurn quarterTurn,
        bool hasOrientation,
        float voxelSize,
        HoverPreviewMode mode = HoverPreviewMode::Normal);

    static void DrawSelectedHighlight(const VoxelCoord& coord, float voxelSize);

    static void DrawSelectedBlocks(
        const std::unordered_set<VoxelCoord, VoxelCoordHash>& coords,
        float voxelSize);

    static void DrawBoundsBox(
        const VoxelBounds& bounds,
        float voxelSize,
        unsigned int edgeColor,
        bool drawFillOverlay = false);

    static void DrawGhostBlocks(
        const std::vector<VoxelBlock>& blocks,
        const BlockRegistry& registry,
        float voxelSize,
        bool isPastePreview,
        const VoxelCoord& coordOffset = {});

    static void DrawOrientationIndicator(
        const VoxelCoord& coord,
        BlockFacing facing,
        BlockQuarterTurn quarterTurn,
        float voxelSize,
        unsigned int arrowColor);

private:
    static int GetWireframeTextureHandle();
};

} // namespace Core3D
