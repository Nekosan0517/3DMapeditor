#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/EditorInputState.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelEditorTypes.h"
#include "core3d/VoxelGridRenderer.h"
#include "core3d/VoxelHistory.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelOperations.h"
#include "core3d/VoxelRaycast.h"
#include "core3d/VoxelRenderer3D.h"
#include "core3d/VoxelSelection.h"
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

// High-level controller for the 3D voxel grid editor (input, editing actions, undo/redo, clipboard, bulk fill).
class VoxelEditor3D {
public:
    VoxelEditor3D(BlockRegistry& registry, ModelCache& modelCache);
    VoxelEditor3D(const VoxelEditor3D&) = delete;
    VoxelEditor3D& operator=(const VoxelEditor3D&) = delete;
    VoxelEditor3D(VoxelEditor3D&&) = delete;
    VoxelEditor3D& operator=(VoxelEditor3D&&) = delete;

    void Update(bool allowMouseInput, bool allowKeyboardInput);
    void RenderScene();

    // Editing, gizmo, selection & clipboard actions
    bool DeleteSelectedBlocks();
    void ToggleRotateGizmo();
    bool IsRotateGizmoVisible() const;
    void ClearSelection(bool recordHistory = true);

    bool CopySelection();
    bool CutSelection();
    bool EnterPasteMode();
    void RotateClipboard(bool clockwise);

    // Bulk plane / cuboid fill & block replace actions
    bool ApplyFill();
    bool ClearFillRegion();
    void SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB, bool recordHistory = true);
    void SetFillCornerA(const VoxelCoord& cornerA);
    void SetFillCornerB(const VoxelCoord& cornerB);
    void SetFillShape(VoxelFillShape shape);
    void ResetFillCorners(bool recordHistory = true);
    std::optional<VoxelBounds> GetActiveFillBounds() const;

    BlockReplaceScopeInfo ResolveReplaceScope() const;
    size_t CountReplaceTargets(const std::string& sourceBlockId) const;
    size_t ReplaceBlocks(
        const std::string& sourceBlockId,
        const std::string& targetBlockId,
        bool preserveOrientation = true);

    // Undo / Redo & scene utilities
    bool Undo();
    bool Redo();
    void PopulateDemoBlocks(bool recordHistory = false);
    void ClearMap();
    bool SaveToJson(const std::string& path);
    bool LoadFromJson(const std::string& path);
    bool RegisterModelBlock(
        const std::string& path,
        const ModelPlacementTransform& transform = {},
        const std::string& displayNameOverride = {},
        BlockFootprint footprint = {});

    void ResetCameraAndSelection();
    void ResetCameraToDefault();
    void OnActivated();
    void SyncInputAfterModal();
    void ResetEditorSessionState();

    // Block-editor mode configuration (color paint & bounded editing region)
    void SetColorPaintMode(bool enabled);
    ColorRGB& PaintColor() { return m_paintColor; }
    const ColorRGB& PaintColor() const { return m_paintColor; }
    bool& PaintEmissive() { return m_paintEmissive; }
    bool PaintEmissive() const { return m_paintEmissive; }
    bool PickColorFromHoveredOrSelected();
    bool PaintSelectedBlocks(const ColorRGB& color);
    bool SetSelectedBlocksEmissive(bool emissive);

    void SetEditBounds(std::optional<VoxelBounds> bounds);
    VoxelCoord ClampCoordToEditBounds(const VoxelCoord& coord) const;
    size_t TrimBlocksToEditBounds();

    // Tool & state accessors (used by UI and workspace)
    void SetToolMode(VoxelToolMode mode);
    VoxelToolMode GetToolMode() const { return m_toolMode; }

    VoxelMap& GetMap() { return m_voxelMap; }
    const VoxelMap& GetMap() const { return m_voxelMap; }
    Camera3D& GetCamera() { return m_camera; }
    const Camera3D& GetCamera() const { return m_camera; }
    const BlockRegistry& GetRegistry() const { return m_registry; }
    const VoxelSelection& GetSelection() const { return m_selection; }
    const VoxelHistory& GetHistory() const { return m_history; }
    const VoxelClipboard& GetClipboard() const { return m_clipboard; }
    VoxelMapRenderOptions& GetMapRenderOptions() { return m_mapRenderOptions; }
    const VoxelMapRenderOptions& GetMapRenderOptions() const { return m_mapRenderOptions; }
    VoxelGridOptions& GetGridOptions() { return m_gridOptions; }
    const VoxelGridOptions& GetGridOptions() const { return m_gridOptions; }
    const VoxelRenderStats& GetLastRenderStats() const { return m_lastRenderStats; }

    size_t GetSelectedBlockIndex() const { return m_selectedBlockIndex; }
    void SetSelectedBlockIndex(size_t idx);
    std::string GetSelectedBlockId() const;
    void SyncSelectedBlockById(const std::string& preferredBlockId);

    int GetActiveLayerY() const { return m_activeLayerY; }
    void SetActiveLayerY(int y) { m_activeLayerY = ClampLayerY(y); }

    BlockFacing GetPlacementFacing() const { return m_placementFacing; }
    void SetPlacementFacing(BlockFacing facing);
    BlockQuarterTurn GetPlacementTurn() const { return m_placementTurn; }
    void SetPlacementTurn(BlockQuarterTurn turn) { m_placementTurn = turn; }
    void RotatePlacementAroundWorldAxis(RotateAxis axis, int quarterSteps);
    bool IsSelectedBlockOrientable() const;
    bool IsBlockOrientable(const VoxelBlock& block) const;
    bool CanRotateCurrentSelection() const;

    bool& RotateHoveredOnWasd() { return m_rotateHoveredOnWasd; }
    bool& AutoFollowPlacedBlock() { return m_autoFollowPlacedBlock; }

    VoxelFillShape GetFillShape() const { return m_fillTool.state.shape; }
    FillSelectionStep GetFillStep() const { return m_fillTool.state.step; }
    bool& FillAutoApplyOnConfirm() { return m_fillTool.autoApplyOnConfirm; }
    const VoxelCoord& FillCornerA() const { return m_fillTool.state.cornerA; }
    const VoxelCoord& FillCornerB() const { return m_fillTool.state.cornerB; }

    const std::string& GetStatusMessage() const { return m_statusMessage; }
    void SetStatusMessage(std::string msg) { m_statusMessage = std::move(msg); }

private:
    // Internal edit & selection operations
    void PlaceBlockAt(const VoxelCoord& coord);
    bool RemoveBlockAt(const VoxelCoord& coord);
    bool RotateBlockAt(const VoxelCoord& coord, BlockOrientStep step);
    bool RotateSelectedBlocks(BlockOrientStep step);
    bool RotateSelectedBlocksAroundAxis(RotateAxis axis, int quarterSteps);
    bool MoveSelectedBlocks(const VoxelCoord& delta);
    void SelectBlockAt(const VoxelCoord& coord);
    void ToggleBlockSelectionAt(const VoxelCoord& coord);
    bool PasteAt(const VoxelCoord& anchorCoord);
    bool PickColorAt(const VoxelCoord& coord);

    // Bounds & state helpers
    bool IsCoordEditable(const VoxelCoord& coord) const;
    bool IsBoundsEditable(const VoxelBounds& bounds) const;
    int ClampLayerY(int layerY) const;
    void FilterBlocksToEditBounds(std::vector<VoxelBlock>& blocks) const;
    VoxelCoord ClampMoveDeltaToEditBounds(const VoxelCoord& delta) const;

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
    bool CommitStateChange(
        std::string label,
        std::unique_ptr<VoxelBatchCommand> mapCmd,
        const std::function<void(VoxelEditorStateSnapshot&)>& mutateAfterState);
    bool CommitMapMutations(
        std::string label,
        const std::vector<VoxelBlock>& addedOrReplaced,
        const std::vector<VoxelCoord>& removedCoords,
        const std::function<void(VoxelEditorStateSnapshot&)>& mutateAfterState = {});
    static void ModifySelectionSnapshot(
        VoxelSelectionSnapshot& snapshot,
        const std::function<void(VoxelSelection&)>& mutator);
    static void ClearSelectionInSnapshot(VoxelEditorStateSnapshot& state);
    static void ReplaceSelectionInSnapshot(
        VoxelEditorStateSnapshot& state,
        const std::vector<VoxelBlock>& blocks,
        const std::optional<VoxelBounds>& boxBounds = std::nullopt);
    bool ApplyHistoryStep(bool isUndo);
    void CancelTransientToolStates();
    void ResetMoveDragState();

    // Input, shortcuts & tool handlers
    void HandleKeyboardShortcuts();
    bool HandleCtrlShortcuts();
    void HandleEscapeCancel();
    void ApplyOrientationStep(BlockOrientStep step);
    void UpdateHoverTarget();
    void FocusCameraOnSelection();
    void HandleMouseActions();
    void HandlePlaceToolClick();
    void HandleBlockSelectClick(const char* selectSuffix);
    void HandleRangeSelectToolClick();
    void HandleFillToolClick();
    void HandlePasteToolClick();
    void UpdateMoveToolDrag();

    // 3D rotation gizmo internals
    void CloseRotateGizmo();
    void CancelRotateGizmoDrag();
    bool IsPlacementRotateGizmoActive() const;
    bool TryGetRotateGizmoTransform(VoxelBounds& outBounds, Vec3& outCenter, float& outRadius) const;
    bool TryHandleRotateGizmoMousePress();
    void UpdateRotateGizmoHoverAndDrag();

    // Scene render helpers
    void RenderEditGrids(float voxelSize) const;
    void RenderToolPreview(float voxelSize, const std::optional<VoxelCoord>& liveSelectEndCoord);
    void RenderSelectionBounds(float voxelSize, const std::optional<VoxelCoord>& liveSelectEndCoord) const;
    void RenderRotateGizmoOverlay();

    VoxelMap m_voxelMap;
    BlockRegistry& m_registry;
    ModelCache& m_modelCache;
    Camera3D m_camera;
    VoxelMapRenderOptions m_mapRenderOptions;
    VoxelGridOptions m_gridOptions;
    VoxelChunkRenderCache m_chunkCache;
    VoxelRenderStats m_lastRenderStats;

    bool m_colorPaintMode = false;
    ColorRGB m_paintColor{ 180, 130, 85 };
    bool m_paintEmissive = false;
    std::optional<VoxelBounds> m_editBounds;

    VoxelSelection m_selection;
    VoxelHistory m_history;
    VoxelClipboard m_clipboard;

    VoxelToolMode m_toolMode = VoxelToolMode::Place;
    size_t m_selectedBlockIndex = 0;
    int m_activeLayerY = 0;
    BlockFacing m_placementFacing = BlockFacing::North;
    BlockFacing m_lastHorizontalPlacementFacing = BlockFacing::North;
    BlockQuarterTurn m_placementTurn = BlockQuarterTurn::Deg0;
    bool m_rotateHoveredOnWasd = true;
    bool m_autoFollowPlacedBlock = false;

    bool m_isSelectingBoxSecondCorner = false;
    std::optional<VoxelCoord> m_selectHoverEndCoord;
    MoveToolState m_moveTool;
    RotateGizmoOverlayState m_rotateOverlay;
    FillToolState m_fillTool;

    std::optional<VoxelRaycastHit> m_hoverHit;
    std::optional<VoxelCoord> m_hoverPlaceCoord;
    std::string m_statusMessage = "準備完了";

    EditorPreviewCache m_previewCache;
    EditorInputState m_input;
};

} // namespace Core3D
