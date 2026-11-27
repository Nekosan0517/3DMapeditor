#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/Camera3D.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelRenderer3D.h"
#include <functional>
#include <optional>
#include <string>

namespace Core3D {

// File dialog abstraction so VoxelEditor3D stays decoupled from Win32 commdlg APIs.
using FileDialogFn = std::function<std::string(
    bool isSave,
    const char* filter,
    const char* defaultName,
    const char* defaultExt)>;

// High-level controller for the 3D voxel grid editor (input, editing actions, rendering, ImGui UI).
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

    // Core editing actions (centralized here to make future Undo/Redo integration straightforward).
    void PlaceBlockAt(const VoxelCoord& coord);
    bool RemoveBlockAt(const VoxelCoord& coord);
    bool RotateBlockAt(const VoxelCoord& coord, bool clockwise);
    void SelectBlockAt(const VoxelCoord& coord);
    void ClearSelection();

    void PopulateDemoBlocks();

    VoxelMap& GetMap() { return m_voxelMap; }
    const VoxelMap& GetMap() const { return m_voxelMap; }

private:
    void HandleKeyboardShortcuts();
    void UpdateHoverTarget();
    void HandleMouseActions();
    void RenderHudOverlay() const;

    bool IsKeyJustPressed(int keyCode);
    bool IsLeftMouseJustPressed();

    VoxelMap m_voxelMap;
    BlockRegistry m_registry;
    ModelCache m_modelCache;
    Camera3D m_camera;
    VoxelRenderOptions m_renderOptions;

    // Selection & placement state
    size_t m_selectedBlockIndex = 0;
    int m_activeLayerY = 0;
    BlockFacing m_placementFacing = BlockFacing::North;
    BlockQuarterTurn m_placementTurn = BlockQuarterTurn::Deg0;
    bool m_rotateHoveredOnR = true;

    // Hover & selection state resolved every frame
    std::optional<VoxelRaycastHit> m_hoverHit;
    std::optional<VoxelCoord> m_hoverPlaceCoord;
    std::optional<VoxelCoord> m_selectedBlockCoord;
    bool m_isDeleteModifierHeld = false;
    bool m_isSelectModifierHeld = false;

    // Status message for ImGui feedback
    std::string m_statusMessage = "Ready (3D Voxel Mode)";

    // Edge-detection & UI click-through suppression states
    bool m_prevLeftMouse = false;
    bool m_prevRightMouse = false;
    bool m_suppressLeftUntilRelease = false;
    bool m_suppressRightUntilRelease = false;
    bool m_prevKeyR = false;
    bool m_prevKeyQ = false;
    bool m_prevKeyE = false;
    bool m_prevKeyUp = false;
    bool m_prevKeyDown = false;
    bool m_prevKeyC = false;
    bool m_prevKeyX = false;
};

} // namespace Core3D
