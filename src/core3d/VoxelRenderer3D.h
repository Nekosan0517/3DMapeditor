#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/Math3D.h"
#include "core3d/ModelCache.h"
#include "core3d/RenderUtil3D.h"
#include "core3d/VoxelChunkMeshCache.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelSelection.h"
#include <unordered_set>
#include <vector>

namespace Core3D {

struct VoxelMapRenderOptions {
    bool showWireframe = true;
    bool showOrientationIndicators = true;
    LightingDisplayMode lightingMode = LightingDisplayMode::EmissiveOnly;
    float ambientBrightness = 1.0f; // 0.05 (night) .. 1.0 (day)
    bool forceAllEmissive = false;  // Preview toggle used by Block Editor when whole-block light is enabled
};

enum class HoverPreviewMode {
    Normal,
    Delete,
    Select,
};

// Stateless 3D renderer for voxel passes, blocks, orientation arrows, and hover/selection previews.
class VoxelRenderer3D {
public:
    static void Begin3DPass(const Camera3D& camera, float ambientBrightness = 1.0f);
    static void End3DPass();
    static void Shutdown();

    static VoxelRenderStats DrawVoxelMap(
        const Camera3D& camera,
        VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache,
        VoxelChunkRenderCache& chunkCache,
        const VoxelMapRenderOptions& options);

    static void DrawHoverPreview(
        const VoxelCoord& coord,
        BlockFacing facing,
        BlockQuarterTurn quarterTurn,
        bool hasOrientation,
        float voxelSize,
        HoverPreviewMode mode = HoverPreviewMode::Normal,
        BlockFootprint footprint = {});

    static void DrawSimpleHoverPreview(
        const VoxelCoord& coord,
        float voxelSize,
        HoverPreviewMode mode = HoverPreviewMode::Normal);

    static void DrawSelectedBlocks(
        const std::unordered_set<VoxelCoord, VoxelCoordHash>& coords,
        float voxelSize);

    static void DrawSelectedBlocks(
        const std::unordered_set<VoxelCoord, VoxelCoordHash>& coords,
        const VoxelMap& map,
        float voxelSize);

    static void DrawBoundsBox(
        const VoxelBounds& bounds,
        float voxelSize,
        ColorU8 edgeColor,
        bool drawFillOverlay = false);

    static void DrawGhostBlocks(
        const std::vector<VoxelBlock>& blocks,
        const BlockRegistry& registry,
        float voxelSize,
        bool isPastePreview,
        const VoxelCoord& coordOffset = {});

    // Shared persistent dynamic batch freed cleanly by Shutdown().
    static DynamicMeshBatch& GetScratchBatch();
};

} // namespace Core3D
