#pragma once

#include "core3d/VoxelBounds.h"
#include "core3d/VoxelOperations.h"
#include "core3d/VoxelRotateGizmo.h"
#include "core3d/VoxelSelection.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

enum class FileDialogKind : uint8_t {
    Json = 0,
    Model3D = 1
};

// File dialog abstraction so Core3D & UI stay decoupled from Win32 commdlg filter strings.
using FileDialogFn = std::function<bool(
    bool isSave,
    FileDialogKind kind,
    std::string& outPath)>;

enum class VoxelToolMode : uint8_t {
    Place = 0,
    Select = 1,
    RangeSelect = 2,
    Fill = 3,
    Move = 4,
    Rotate = 5,
    Paste = 6
};

const char* ToolModeToDisplayName(VoxelToolMode mode);

enum class FillSelectionStep : uint8_t {
    Idle = 0,
    SelectPlaneXZ = 1,
    SelectHeightY = 2,
    Ready = 3
};

const char* FillStepToDisplayName(FillSelectionStep step);

enum class BlockReplaceScope : uint8_t {
    AllMap = 0,
    FillRange = 1,
    SelectionBox = 2,
    SelectedBlocks = 3
};

struct BlockReplaceScopeInfo {
    BlockReplaceScope scope = BlockReplaceScope::AllMap;
    std::optional<VoxelBounds> bounds;
    size_t selectedBlockCount = 0;

    bool operator==(const BlockReplaceScopeInfo&) const = default;
};

struct VoxelFillStateSnapshot {
    FillSelectionStep step = FillSelectionStep::Idle;
    VoxelCoord cornerA{ 0, 0, 0 };
    VoxelCoord cornerB{ 0, 0, 0 };
    VoxelFillShape shape = VoxelFillShape::SolidBox;
    bool verticalUseXY = true;

    void Reset() {
        step = FillSelectionStep::Idle;
        cornerA = { 0, 0, 0 };
        cornerB = { 0, 0, 0 };
    }

    bool operator==(const VoxelFillStateSnapshot&) const = default;
};

struct VoxelEditorStateSnapshot {
    VoxelToolMode toolMode = VoxelToolMode::Place;
    VoxelSelectionSnapshot selection;
    bool isSelectingBoxSecondCorner = false;
    VoxelFillStateSnapshot fill;

    bool operator==(const VoxelEditorStateSnapshot&) const = default;
};

struct MoveToolState {
    bool isDragging = false;
    int dragPlaneY = 0;
    VoxelCoord startCoord{ 0, 0, 0 };
    VoxelCoord delta{ 0, 0, 0 };

    void Reset() {
        isDragging = false;
        dragPlaneY = 0;
        startCoord = { 0, 0, 0 };
        delta = { 0, 0, 0 };
    }
};

struct FillToolState {
    VoxelFillStateSnapshot state;
    bool autoApplyOnConfirm = false;
    std::optional<VoxelCoord> hoverPlaneCoord;
    std::optional<int> hoverHeightY;

    void ClearHover() {
        hoverPlaneCoord.reset();
        hoverHeightY.reset();
    }
};

struct RotateGizmoOverlayState {
    RotateGizmoState gizmo;
    bool active = false;
    bool isPlacementTarget = false;
    VoxelCoord placementAnchor{ 0, 0, 0 };
    std::vector<VoxelBlock> previewBaseBlocks;

    void CancelDrag() {
        gizmo.CancelDrag();
        previewBaseBlocks.clear();
    }

    void Reset() {
        gizmo.Reset();
        active = false;
        isPlacementTarget = false;
        previewBaseBlocks.clear();
    }
};

struct EditorPreviewCache {
    struct FillKey {
        VoxelBounds bounds{};
        VoxelFillShape shape = VoxelFillShape::SolidBox;
        std::string blockId;
        BlockFootprint footprint{};
        BlockFacing facing = BlockFacing::North;
        BlockQuarterTurn quarterTurn = BlockQuarterTurn::Deg0;
        bool useCustomColor = false;
        ColorRGB customColor{ 200, 200, 200 };
        std::optional<VoxelBounds> editBounds;
        bool valid = false;

        bool operator==(const FillKey&) const = default;
    };

    struct PasteKey {
        VoxelCoord cursor{};
        uint64_t clipboardVersion = 0;
        std::optional<VoxelBounds> editBounds;
        bool valid = false;

        bool operator==(const PasteKey&) const = default;
    };

    struct RotateKey {
        RotateAxis dragAxis = RotateAxis::Y;
        int snappedQuarterSteps = 0;
        size_t baseBlockCount = 0;
        VoxelCoord baseOrigin{};
        VoxelBounds bounds{};
        bool rotateOrientations = true;
        bool valid = false;

        bool operator==(const RotateKey&) const = default;
    };

    FillKey fillKey;
    std::vector<VoxelBlock> fillBlocks;
    bool moveValid = false;
    uint64_t moveMapVersion = 0;
    std::vector<VoxelBlock> moveBlocks;
    PasteKey pasteKey;
    std::vector<VoxelBlock> pasteBlocks;
    RotateKey rotateKey;
    std::vector<VoxelBlock> rotatedBlocks;
    std::optional<VoxelBounds> rotatedBounds;

    void InvalidateFill() { fillKey = {}; fillBlocks.clear(); }
    void InvalidateMove() { moveValid = false; moveMapVersion = 0; moveBlocks.clear(); }
    void InvalidatePaste() { pasteKey = {}; pasteBlocks.clear(); }
    void InvalidateRotate() { rotateKey = {}; rotatedBlocks.clear(); rotatedBounds.reset(); }
    void InvalidateAll() { InvalidateFill(); InvalidateMove(); InvalidatePaste(); InvalidateRotate(); }
};

} // namespace Core3D

