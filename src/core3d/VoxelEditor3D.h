#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelHistory.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelOperations.h"
#include "core3d/VoxelRenderer3D.h"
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
    Fill = 2,
    Move = 3,
    Paste = 4
};

const char* ToolModeToDisplayName(VoxelToolMode mode);

// High-level controller for the 3D voxel grid editor (input, editing actions, undo/redo, clipboard, bulk fill).
class VoxelEditor3D {
public:
    VoxelEditor3D();

    void Update(bool allowMouseInput, bool allowKeyboardInput);
    void RenderScene(int screenWidth, int screenHeight);
    void RenderUI(
        int screenWidth,
        int screenHeight,
        const FileDialogFn& openFileDialog,
        const std::function<void()>& onSwitchTo2D,
        const std::function<std::vector<BlockData>()>& getLegacy2DBlocks);

    // Undoable editing actions
    void PlaceBlockAt(const VoxelCoord& coord);
    bool RemoveBlockAt(const VoxelCoord& coord);
    bool DeleteSelectedBlocks();
    bool RotateBlockAt(const VoxelCoord& coord, bool clockwise);
    bool RotateSelectedBlocks(bool clockwise);
    bool MoveSelectedBlocks(const VoxelCoord& delta);

    // Selection actions
    void SelectBlockAt(const VoxelCoord& coord);
    void ToggleBlockSelectionAt(const VoxelCoord& coord);
    void ClearSelection();

    // Clipboard & paste actions
    bool CopySelection();
    bool CutSelection();
    bool EnterPasteMode();
    bool PasteAt(const VoxelCoord& anchorCoord);
    void RotateClipboard(bool clockwise);

    // Bulk plane / cuboid fill actions
    bool ApplyFill();
    bool ClearFillRegion();
    void SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB);
    void ResetFillCorners();
    std::optional<VoxelBounds> GetActiveFillBounds() const;

    // Undo / Redo
    bool Undo();
    bool Redo();

    // Scene utilities (undoable except JSON load)
    void PopulateDemoBlocks(bool recordHistory = false);
    void ImportLegacy2DBlocks(const std::vector<BlockData>& legacyBlocks);
    void ClearMap();
    bool SaveToJson(const std::string& path);
    bool LoadFromJson(const std::string& path);
    bool RegisterModelBlock(const std::string& path);

    void ResetCameraAndSelection();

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

    size_t GetSelectedBlockIndex() const { return m_selectedBlockIndex; }
    void SetSelectedBlockIndex(size_t idx);

    int& ActiveLayerY() { return m_activeLayerY; }
    int GetActiveLayerY() const { return m_activeLayerY; }

    BlockFacing& PlacementFacing() { return m_placementFacing; }
    BlockQuarterTurn& PlacementTurn() { return m_placementTurn; }
    bool& RotateHoveredOnR() { return m_rotateHoveredOnR; }

    VoxelFillShape& FillShape() { return m_fillShape; }
    VoxelFillShape GetFillShape() const { return m_fillShape; }
    bool& FillAutoApplyOnSecondClick() { return m_fillAutoApplyOnSecondClick; }
    VoxelCoord& FillCornerA() { return m_fillCornerA; }
    VoxelCoord& FillCornerB() { return m_fillCornerB; }
    bool HasFillCornerA() const { return m_hasFillCornerA; }
    bool HasFillCornerB() const { return m_hasFillCornerB; }
    void SetFillHasBothCorners(bool enabled);

    const std::string& GetStatusMessage() const { return m_statusMessage; }
    void SetStatusMessage(std::string msg) { m_statusMessage = std::move(msg); }

private:
    VoxelBlock MakePlacementTemplateBlock(const VoxelCoord& coord) const;
    std::optional<VoxelCoord> GetCurrentGridCursorCoord(bool preferExistingBlock) const;

    void HandleKeyboardShortcuts();
    void UpdateHoverTarget();
    void HandleMouseActions();
    void HandlePlaceToolClick();
    void HandleSelectToolClick();
    void HandleFillToolClick();
    void HandlePasteToolClick();
    void UpdateMoveToolDrag(bool canUseLeftMouse, bool leftDown);

    void UpdateKeyStates(bool allowKeyboardInput);
    bool IsKeyJustPressed(int keyCode) const;
    bool IsLeftMouseJustPressed();

    VoxelMap m_voxelMap;
    BlockRegistry m_registry;
    ModelCache m_modelCache;
    Camera3D m_camera;
    VoxelRenderOptions m_renderOptions;

    VoxelSelection m_selection;
    VoxelHistory m_history;
    VoxelClipboard m_clipboard;

    // Active tool & placement settings
    VoxelToolMode m_toolMode = VoxelToolMode::Place;
    size_t m_selectedBlockIndex = 0;
    int m_activeLayerY = 0;
    BlockFacing m_placementFacing = BlockFacing::North;
    BlockQuarterTurn m_placementTurn = BlockQuarterTurn::Deg0;
    bool m_rotateHoveredOnR = true;

    // Select-box 2-click state
    bool m_isSelectingBoxSecondCorner = false;

    // Move tool drag state
    bool m_isDraggingMove = false;
    int m_moveDragPlaneY = 0;
    VoxelCoord m_moveStartCoord{ 0, 0, 0 };
    VoxelCoord m_moveDelta{ 0, 0, 0 };

    // Bulk fill state
    VoxelFillShape m_fillShape = VoxelFillShape::PlaneXZ;
    bool m_fillAutoApplyOnSecondClick = false;
    bool m_hasFillCornerA = false;
    bool m_hasFillCornerB = false;
    VoxelCoord m_fillCornerA{ 0, 0, 0 };
    VoxelCoord m_fillCornerB{ 0, 0, 0 };

    // Hover state resolved every frame
    std::optional<VoxelRaycastHit> m_hoverHit;
    std::optional<VoxelCoord> m_hoverPlaceCoord;
    bool m_isShiftHeld = false;
    bool m_isCtrlHeld = false;

    // Status message for ImGui feedback
    std::string m_statusMessage = "Ready (3D Voxel Mode)";

    // Edge-detection & UI click-through suppression states
    bool m_prevLeftMouse = false;
    bool m_prevRightMouse = false;
    bool m_suppressLeftUntilRelease = false;
    bool m_suppressRightUntilRelease = false;
    std::array<bool, 256> m_prevKeys{};
    std::array<bool, 256> m_currKeys{};
};

} // namespace Core3D
