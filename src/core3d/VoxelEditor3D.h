#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelHistory.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelOperations.h"
#include "core3d/VoxelRenderer3D.h"
#include "core3d/VoxelRotateGizmo.h"
#include "core3d/VoxelSelection.h"
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

// File dialog abstraction so VoxelEditor3D stays decoupled from Win32 commdlg APIs.
using FileDialogFn = std::function<std::string(
    bool isSave,
    const char* filter,
    const char* defaultName,
    const char* defaultExt)>;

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

struct VoxelFillStateSnapshot {
    FillSelectionStep step = FillSelectionStep::Idle;
    VoxelCoord cornerA{ 0, 0, 0 };
    VoxelCoord cornerB{ 0, 0, 0 };
    VoxelFillShape shape = VoxelFillShape::SolidBox;
    bool verticalUseXY = true;

    bool operator==(const VoxelFillStateSnapshot& other) const {
        return step == other.step &&
               cornerA == other.cornerA &&
               cornerB == other.cornerB &&
               shape == other.shape &&
               verticalUseXY == other.verticalUseXY;
    }
    bool operator!=(const VoxelFillStateSnapshot& other) const {
        return !(*this == other);
    }
};

struct VoxelEditorStateSnapshot {
    VoxelToolMode toolMode = VoxelToolMode::Place;
    VoxelSelectionSnapshot selection;
    bool isSelectingBoxSecondCorner = false;
    VoxelFillStateSnapshot fill;

    bool operator==(const VoxelEditorStateSnapshot& other) const {
        return toolMode == other.toolMode &&
               selection == other.selection &&
               isSelectingBoxSecondCorner == other.isSelectingBoxSecondCorner &&
               fill == other.fill;
    }
    bool operator!=(const VoxelEditorStateSnapshot& other) const {
        return !(*this == other);
    }
};

// High-level controller for the 3D voxel grid editor (input, editing actions, undo/redo, clipboard, bulk fill).
class VoxelEditor3D {
public:
    VoxelEditor3D(BlockRegistry& registry, ModelCache& modelCache);
    VoxelEditor3D(const VoxelEditor3D&) = delete;
    VoxelEditor3D& operator=(const VoxelEditor3D&) = delete;
    VoxelEditor3D(VoxelEditor3D&&) = delete;
    VoxelEditor3D& operator=(VoxelEditor3D&&) = delete;

    void Update(bool allowMouseInput, bool allowKeyboardInput);
    void RenderScene(int screenWidth, int screenHeight);
    void RenderUI(
        int screenWidth,
        int screenHeight,
        const FileDialogFn& openFileDialog);

    // Undoable editing actions
    void PlaceBlockAt(const VoxelCoord& coord);
    bool RemoveBlockAt(const VoxelCoord& coord);
    bool DeleteSelectedBlocks();
    bool RotateBlockAt(const VoxelCoord& coord, BlockOrientStep step);
    bool RotateSelectedBlocks(BlockOrientStep step);
    bool RotateSelectedBlocksAroundAxis(RotateAxis axis, int quarterSteps);
    bool MoveSelectedBlocks(const VoxelCoord& delta);

    // 3D rotation gizmo controls (R key toggle & Rotate tool)
    void ToggleRotateGizmo();
    void CloseRotateGizmo();
    bool IsRotateGizmoVisible() const;
    bool IsPlacementRotateGizmoActive() const;
    bool IsDraggingRotateGizmo() const { return m_rotateGizmo.isDragging; }

    // Selection actions
    void SelectBlockAt(const VoxelCoord& coord);
    void ToggleBlockSelectionAt(const VoxelCoord& coord);
    void ClearSelection(bool recordHistory = true);

    // Clipboard & paste actions
    bool CopySelection();
    bool CutSelection();
    bool EnterPasteMode();
    bool PasteAt(const VoxelCoord& anchorCoord);
    void RotateClipboard(bool clockwise);

    // Bulk plane / cuboid fill actions
    bool ApplyFill();
    bool ClearFillRegion();
    void SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB, bool recordHistory = true);
    void SetFillCornerA(const VoxelCoord& cornerA);
    void SetFillCornerB(const VoxelCoord& cornerB);
    void SetFillShape(VoxelFillShape shape);
    void ResetFillCorners(bool recordHistory = true);
    std::optional<VoxelBounds> GetActiveFillBounds() const;

    // Undo / Redo
    bool Undo();
    bool Redo();

    // Scene utilities (undoable except JSON load)
    void PopulateDemoBlocks(bool recordHistory = false);
    void ClearMap();
    bool SaveToJson(const std::string& path);
    bool LoadFromJson(const std::string& path);
    bool RegisterModelBlock(const std::string& path);

    void ResetCameraAndSelection();
    void ResetCameraToDefault();
    void OnActivated();
    void ResetEditorSessionState();

    // Block-editor mode configuration (color paint & bounded editing region)
    void SetColorPaintMode(bool enabled);
    bool IsColorPaintMode() const { return m_colorPaintMode; }
    ColorRGB& PaintColor() { return m_paintColor; }
    const ColorRGB& PaintColor() const { return m_paintColor; }
    bool PickColorFromHoveredOrSelected();
    bool PickColorAt(const VoxelCoord& coord);

    void SetEditBounds(std::optional<VoxelBounds> bounds);
    const std::optional<VoxelBounds>& GetEditBounds() const { return m_editBounds; }
    bool IsCoordEditable(const VoxelCoord& coord) const;
    VoxelCoord ClampCoordToEditBounds(const VoxelCoord& coord) const;
    int ClampLayerY(int layerY) const;
    void FilterBlocksToEditBounds(std::vector<VoxelBlock>& blocks) const;
    size_t TrimBlocksToEditBounds();

    // Tool & state accessors (used by VoxelEditorUI and tests)
    void SetToolMode(VoxelToolMode mode);
    VoxelToolMode GetToolMode() const { return m_toolMode; }

    VoxelMap& GetMap() { return m_voxelMap; }
    const VoxelMap& GetMap() const { return m_voxelMap; }
    const BlockRegistry& GetRegistry() const { return m_registry; }
    const VoxelSelection& GetSelection() const { return m_selection; }
    const VoxelHistory& GetHistory() const { return m_history; }
    const VoxelClipboard& GetClipboard() const { return m_clipboard; }
    VoxelRenderOptions& GetRenderOptions() { return m_renderOptions; }
    const VoxelRenderOptions& GetRenderOptions() const { return m_renderOptions; }
    const VoxelRenderStats& GetLastRenderStats() const { return m_lastRenderStats; }

    size_t GetSelectedBlockIndex() const { return m_selectedBlockIndex; }
    void SetSelectedBlockIndex(size_t idx);
    std::string GetSelectedBlockId() const;
    void SyncSelectedBlockById(const std::string& preferredBlockId);

    int& ActiveLayerY() { return m_activeLayerY; }
    int GetActiveLayerY() const { return m_activeLayerY; }
    void SetActiveLayerY(int y) { m_activeLayerY = ClampLayerY(y); }

    BlockFacing& PlacementFacing() { return m_placementFacing; }
    BlockQuarterTurn& PlacementTurn() { return m_placementTurn; }
    bool& RotateHoveredOnR() { return m_rotateHoveredOnR; }
    bool& AutoFollowPlacedBlock() { return m_autoFollowPlacedBlock; }

    VoxelFillShape GetFillShape() const { return m_fillShape; }
    FillSelectionStep GetFillStep() const { return m_fillStep; }
    bool& FillAutoApplyOnConfirm() { return m_fillAutoApplyOnConfirm; }
    const VoxelCoord& FillCornerA() const { return m_fillCornerA; }
    const VoxelCoord& FillCornerB() const { return m_fillCornerB; }
    bool HasFillCornerA() const { return m_fillStep != FillSelectionStep::Idle; }
    bool HasFillCornerB() const { return m_fillStep == FillSelectionStep::Ready; }

    const std::string& GetStatusMessage() const { return m_statusMessage; }
    void SetStatusMessage(std::string msg) { m_statusMessage = std::move(msg); }

private:
    const BlockDefinition* GetSelectedBlockDefinition() const;
    VoxelBlock MakePlacementTemplateBlock(const VoxelCoord& coord) const;
    std::optional<VoxelCoord> GetCurrentGridCursorCoord(bool preferExistingBlock) const;
    VoxelEditorStateSnapshot CaptureEditorStateSnapshot() const;
    void RestoreEditorStateSnapshot(const VoxelEditorStateSnapshot& snapshot);
    bool ExecuteWithStateHistory(
        std::string label,
        std::unique_ptr<VoxelBatchCommand> mapCmd,
        const VoxelEditorStateSnapshot& beforeState,
        const VoxelEditorStateSnapshot& afterState);
    // Side effect: executes mapCmd via VoxelHistory and transitions editor state snapshot.
    bool CommitStateChange(
        std::string label,
        std::unique_ptr<VoxelBatchCommand> mapCmd,
        const std::function<void(VoxelEditorStateSnapshot&)>& mutateAfterState);
    static void ModifySelectionSnapshot(
        VoxelSelectionSnapshot& snapshot,
        const std::function<void(VoxelSelection&)>& mutator);
    static void ClearSelectionInSnapshot(VoxelEditorStateSnapshot& state);
    // Side effect: executes Undo or Redo on m_history/m_voxelMap and updates selection & status message.
    bool ApplyHistoryStep(bool isUndo);
    void CancelTransientToolStates();
    VoxelCoord ClampMoveDeltaToEditBounds(const VoxelCoord& delta) const;

    void HandleKeyboardShortcuts();
    void UpdateHoverTarget();
    void FocusCameraOnSelection();
    void HandleMouseActions();
    void HandlePlaceToolClick();
    void HandleSelectToolClick();
    void HandleRangeSelectToolClick();
    void HandleFillToolClick();
    void HandleRotateToolClick();
    void HandlePasteToolClick();
    void UpdateMoveToolDrag(bool canUseLeftMouse, bool leftDown);

    bool TryGetRotateGizmoTransform(VoxelCoord& outPivotCoord, VECTOR& outCenter, float& outRadius) const;
    bool TryHandleRotateGizmoMousePress();
    void UpdateRotateGizmoHoverAndDrag(bool allowMouseInput, bool canUseLeftMouse, bool leftDown);
    void RenderRotateGizmoOverlay() const;

    void UpdateKeyStates(bool allowKeyboardInput);
    bool IsKeyJustPressed(int keyCode) const;
    bool IsLeftMouseJustPressed();

    VoxelMap m_voxelMap;
    BlockRegistry& m_registry;
    ModelCache& m_modelCache;
    Camera3D m_camera;
    VoxelRenderOptions m_renderOptions;
    VoxelChunkRenderCache m_chunkCache;
    VoxelRenderStats m_lastRenderStats;

    bool m_colorPaintMode = false;
    ColorRGB m_paintColor{ 180, 130, 85 };
    std::optional<VoxelBounds> m_editBounds;

    VoxelSelection m_selection;
    VoxelHistory m_history;
    VoxelClipboard m_clipboard;

    // Active tool & placement settings
    VoxelToolMode m_toolMode = VoxelToolMode::Place;
    size_t m_selectedBlockIndex = 0;
    int m_activeLayerY = 0;
    BlockFacing m_placementFacing = BlockFacing::North;
    BlockFacing m_lastHorizontalPlacementFacing = BlockFacing::North;
    BlockQuarterTurn m_placementTurn = BlockQuarterTurn::Deg0;
    bool m_rotateHoveredOnR = true;
    bool m_autoFollowPlacedBlock = false;

    // Select-box 2-click state
    bool m_isSelectingBoxSecondCorner = false;
    std::optional<VoxelCoord> m_selectHoverEndCoord;

    // Move tool drag state
    bool m_isDraggingMove = false;
    int m_moveDragPlaneY = 0;
    VoxelCoord m_moveStartCoord{ 0, 0, 0 };
    VoxelCoord m_moveDelta{ 0, 0, 0 };

    // 3D rotation gizmo state
    RotateGizmoState m_rotateGizmo;
    std::vector<VoxelBlock> m_rotatePreviewBaseBlocks;

    // Bulk fill state (3-step: Origin -> Plane XZ -> Height Y -> Ready)
    VoxelFillShape m_fillShape = VoxelFillShape::SolidBox;
    bool m_fillAutoApplyOnConfirm = false;
    FillSelectionStep m_fillStep = FillSelectionStep::Idle;
    VoxelCoord m_fillCornerA{ 0, 0, 0 };
    VoxelCoord m_fillCornerB{ 0, 0, 0 };
    std::optional<VoxelCoord> m_fillHoverPlaneCoord;
    std::optional<int> m_fillHoverHeightY;
    bool m_fillVerticalUseXY = true;

    // Hover state resolved every frame
    std::optional<VoxelRaycastHit> m_hoverHit;
    std::optional<VoxelCoord> m_hoverPlaceCoord;
    bool m_isShiftHeld = false;
    bool m_isCtrlHeld = false;
    bool m_isAltHeld = false;

    // Status message for ImGui feedback
    std::string m_statusMessage = "準備完了";

    // Cached preview geometry to avoid rebuilding massive ghost arrays every frame
    struct FillPreviewCacheKey {
        VoxelBounds bounds{};
        VoxelFillShape shape = VoxelFillShape::SolidBox;
        std::string blockId;
        bool useCustomColor = false;
        ColorRGB customColor{ 200, 200, 200 };
        std::optional<VoxelBounds> editBounds;
        bool valid = false;

        bool operator==(const FillPreviewCacheKey& other) const = default;
    };
    FillPreviewCacheKey m_fillPreviewCacheKey;
    std::vector<VoxelBlock> m_cachedFillPreviewBlocks;
    bool m_movePreviewCacheValid = false;
    uint64_t m_movePreviewMapVersion = 0;
    std::vector<VoxelBlock> m_cachedMovePreviewBlocks;

    // Edge-detection & UI click-through suppression states
    bool m_prevLeftMouse = false;
    bool m_prevRightMouse = false;
    bool m_suppressLeftUntilRelease = false;
    bool m_suppressRightUntilRelease = false;
    std::array<bool, 256> m_prevKeys{};
    std::array<bool, 256> m_currKeys{};
};

} // namespace Core3D
