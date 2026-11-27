#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/MapJsonSerializer.h"
#include "core3d/VoxelEditorUI.h"
#include <algorithm>
#include <filesystem>

namespace Core3D {

const char* ToolModeToDisplayName(VoxelToolMode mode) {
    switch (mode) {
        case VoxelToolMode::Place:  return "Place";
        case VoxelToolMode::Select: return "Select";
        case VoxelToolMode::Fill:   return "Fill (Plane/Box)";
        case VoxelToolMode::Move:   return "Move";
        case VoxelToolMode::Paste:  return "Paste";
    }
    return "Place";
}

VoxelEditor3D::VoxelEditor3D() {
    m_camera.Reset();
}

void VoxelEditor3D::Update(bool allowMouseInput, bool allowKeyboardInput) {
    const int mouseButtons = GetMouseInput();
    const bool leftDown = (mouseButtons & MOUSE_INPUT_LEFT) != 0;
    const bool rightDown = (mouseButtons & MOUSE_INPUT_RIGHT) != 0;

    if (!leftDown) {
        m_suppressLeftUntilRelease = false;
    }
    if (!rightDown) {
        m_suppressRightUntilRelease = false;
    }

    if (!allowMouseInput) {
        if (leftDown) {
            m_suppressLeftUntilRelease = true;
        }
        if (rightDown) {
            m_suppressRightUntilRelease = true;
        }
    }

    const bool canUseLeftMouse = allowMouseInput && !m_suppressLeftUntilRelease;
    const bool canUseRightMouse = allowMouseInput && !m_suppressRightUntilRelease;

    // Ensure DxLib camera matrices are up-to-date before ScreenToRay() raycasting.
    m_camera.ApplyToDxLib();

    if (allowMouseInput) {
        UpdateHoverTarget();
    }
    else {
        m_hoverHit.reset();
        m_hoverPlaceCoord.reset();
    }

    // On right mouse press, orbit around the explicitly selected pivot block (if any).
    if (canUseRightMouse && rightDown && !m_prevRightMouse) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        if (auto pivotCoord = m_selection.GetPrimaryCoord()) {
            const float s = m_voxelMap.GetVoxelSize();
            VECTOR pivot = VGet(
                static_cast<float>(pivotCoord->x) * s,
                static_cast<float>(pivotCoord->y) * s,
                static_cast<float>(pivotCoord->z) * s);
            m_camera.FocusOnPreservingPosition(pivot);
        }
    }
    m_prevRightMouse = rightDown;

    m_camera.Update(canUseRightMouse);
    m_camera.ApplyToDxLib();

    UpdateKeyStates(allowKeyboardInput);
    m_isShiftHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LSHIFT] || m_currKeys[KEY_INPUT_RSHIFT]);
    m_isCtrlHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LCONTROL] || m_currKeys[KEY_INPUT_RCONTROL]);

    if (allowKeyboardInput) {
        HandleKeyboardShortcuts();
    }

    if (canUseLeftMouse) {
        HandleMouseActions();
    }
    else {
        m_prevLeftMouse = leftDown;
    }

    UpdateMoveToolDrag(canUseLeftMouse, leftDown);
}

void VoxelEditor3D::UpdateKeyStates(bool allowKeyboardInput) {
    m_prevKeys = m_currKeys;
    char keyBuf[256] = {};
    if (allowKeyboardInput && GetHitKeyStateAll(keyBuf) == 0) {
        for (size_t i = 0; i < 256; ++i) {
            m_currKeys[i] = (keyBuf[i] != 0);
        }
    }
    else {
        m_currKeys.fill(false);
    }
}

bool VoxelEditor3D::IsKeyJustPressed(int keyCode) const {
    if (keyCode < 0 || keyCode >= 256) {
        return false;
    }
    return m_currKeys[static_cast<size_t>(keyCode)] &&
           !m_prevKeys[static_cast<size_t>(keyCode)];
}

bool VoxelEditor3D::IsLeftMouseJustPressed() {
    bool now = (GetMouseInput() & MOUSE_INPUT_LEFT) != 0;
    bool triggered = now && !m_prevLeftMouse;
    m_prevLeftMouse = now;
    return triggered;
}

void VoxelEditor3D::UpdateHoverTarget() {
    int mx = 0;
    int my = 0;
    GetMousePoint(&mx, &my);

    Ray3D ray = m_camera.ScreenToRay(mx, my);
    m_hoverHit = RaycastVoxelMap(ray, m_voxelMap);

    if (m_hoverHit) {
        m_hoverPlaceCoord = m_hoverHit->adjacentCoord;
    }
    else {
        m_hoverPlaceCoord = RaycastEditPlane(
            ray,
            m_activeLayerY,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
    }
}

std::optional<VoxelCoord> VoxelEditor3D::GetCurrentGridCursorCoord(bool preferExistingBlock) const {
    if (preferExistingBlock && m_hoverHit) {
        return m_hoverHit->hitCoord;
    }
    if (m_hoverPlaceCoord) {
        return m_hoverPlaceCoord;
    }
    if (m_hoverHit) {
        return m_hoverHit->hitCoord;
    }
    return std::nullopt;
}

void VoxelEditor3D::HandleKeyboardShortcuts() {
    // Ctrl shortcuts: Undo / Redo / Copy / Cut / Paste
    if (m_isCtrlHeld) {
        if (IsKeyJustPressed(KEY_INPUT_Z)) {
            if (m_isShiftHeld) {
                Redo();
            }
            else {
                Undo();
            }
            return;
        }
        if (IsKeyJustPressed(KEY_INPUT_Y)) {
            Redo();
            return;
        }
        if (IsKeyJustPressed(KEY_INPUT_C)) {
            CopySelection();
            return;
        }
        if (IsKeyJustPressed(KEY_INPUT_X)) {
            CutSelection();
            return;
        }
        if (IsKeyJustPressed(KEY_INPUT_V)) {
            EnterPasteMode();
            return;
        }
        return;
    }

    // Tool switching: 1 = Place, 2 = Select, 3 = Fill, 4 = Move
    if (IsKeyJustPressed(KEY_INPUT_1)) {
        SetToolMode(VoxelToolMode::Place);
    }
    if (IsKeyJustPressed(KEY_INPUT_2)) {
        SetToolMode(VoxelToolMode::Select);
    }
    if (IsKeyJustPressed(KEY_INPUT_3)) {
        SetToolMode(VoxelToolMode::Fill);
    }
    if (IsKeyJustPressed(KEY_INPUT_4)) {
        SetToolMode(VoxelToolMode::Move);
    }

    // Confirm Fill with Enter
    if (m_toolMode == VoxelToolMode::Fill && IsKeyJustPressed(KEY_INPUT_RETURN)) {
        ApplyFill();
    }

    // Rotate (R / Shift+R)
    if (IsKeyJustPressed(KEY_INPUT_R)) {
        bool clockwise = !m_isShiftHeld;
        if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
            RotateClipboard(clockwise);
        }
        else if (m_selection.GetSelectedBlockCount() > 1) {
            RotateSelectedBlocks(clockwise);
        }
        else if (m_rotateHoveredOnR && m_hoverHit) {
            if (RotateBlockAt(m_hoverHit->hitCoord, clockwise)) {
                m_statusMessage = clockwise ? "Rotated hovered block +90 deg" : "Rotated hovered block -90 deg";
            }
        }
        else if (auto primary = m_selection.GetPrimaryCoord(); primary && m_voxelMap.HasBlock(*primary)) {
            if (RotateBlockAt(*primary, clockwise)) {
                m_statusMessage = clockwise ? "Rotated selected block +90 deg" : "Rotated selected block -90 deg";
            }
        }
        else {
            if (clockwise) {
                RotateBlockClockwise(m_placementFacing, m_placementTurn);
            }
            else {
                RotateBlockCounterClockwise(m_placementFacing, m_placementTurn);
            }
            m_statusMessage = std::string("Placement facing: ") + FacingToString(m_placementFacing);
        }
    }

    // Active Layer Y
    if (IsKeyJustPressed(KEY_INPUT_Q) || IsKeyJustPressed(KEY_INPUT_DOWN)) {
        m_activeLayerY -= 1;
        if (m_isDraggingMove) {
            m_moveDragPlaneY -= 1;
        }
    }
    if (IsKeyJustPressed(KEY_INPUT_E) || IsKeyJustPressed(KEY_INPUT_UP)) {
        m_activeLayerY += 1;
        if (m_isDraggingMove) {
            m_moveDragPlaneY += 1;
        }
    }

    // Camera & selection reset
    if (IsKeyJustPressed(KEY_INPUT_C)) {
        ResetCameraAndSelection();
    }

    // Delete (X / Delete / Backspace)
    if (IsKeyJustPressed(KEY_INPUT_X) ||
        IsKeyJustPressed(KEY_INPUT_DELETE) ||
        IsKeyJustPressed(KEY_INPUT_BACK)) {
        if (!DeleteSelectedBlocks()) {
            if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
                m_statusMessage = "Deleted hovered block";
            }
        }
    }
}

void VoxelEditor3D::HandleMouseActions() {
    if (!IsLeftMouseJustPressed()) {
        return;
    }

    // Ctrl+Click always selects/toggles blocks regardless of active tool (except Paste).
    if (m_isCtrlHeld && m_toolMode != VoxelToolMode::Paste) {
        if (m_hoverHit) {
            if (m_isShiftHeld) {
                ToggleBlockSelectionAt(m_hoverHit->hitCoord);
            }
            else {
                SelectBlockAt(m_hoverHit->hitCoord);
                m_statusMessage = "Selected block at (" +
                    std::to_string(m_hoverHit->hitCoord.x) + ", " +
                    std::to_string(m_hoverHit->hitCoord.y) + ", " +
                    std::to_string(m_hoverHit->hitCoord.z) + ")";
            }
        }
        else if (!m_isShiftHeld) {
            ClearSelection();
            m_statusMessage = "Selection cleared";
        }
        return;
    }

    switch (m_toolMode) {
        case VoxelToolMode::Place:  HandlePlaceToolClick();  break;
        case VoxelToolMode::Select: HandleSelectToolClick(); break;
        case VoxelToolMode::Fill:   HandleFillToolClick();   break;
        case VoxelToolMode::Move: {
            m_selection.PruneMissingBlocks(m_voxelMap);
            if (!m_selection.HasSelectedBlocks() && !m_selection.HasBox()) {
                m_statusMessage = "Move: no blocks selected (use Select tool or Ctrl+Click)";
                break;
            }
            auto cursor = GetCurrentGridCursorCoord(true);
            if (!cursor) {
                break;
            }
            m_isDraggingMove = true;
            m_moveStartCoord = *cursor;
            m_moveDragPlaneY = cursor->y;
            m_moveDelta = { 0, 0, 0 };
            m_statusMessage = "Dragging selection... (release Left Mouse to place, Q/E for Y)";
            break;
        }
        case VoxelToolMode::Paste:  HandlePasteToolClick();  break;
    }
}

void VoxelEditor3D::HandlePlaceToolClick() {
    if (m_isShiftHeld) {
        if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
            m_statusMessage = "Deleted block";
        }
        return;
    }

    if (m_hoverPlaceCoord) {
        PlaceBlockAt(*m_hoverPlaceCoord);
    }
}

void VoxelEditor3D::HandleSelectToolClick() {
    auto cursor = GetCurrentGridCursorCoord(true);
    if (!cursor) {
        return;
    }

    if (m_isShiftHeld) {
        if (m_hoverHit) {
            ToggleBlockSelectionAt(m_hoverHit->hitCoord);
        }
        return;
    }

    if (!m_isSelectingBoxSecondCorner) {
        m_selection.BeginBox(*cursor);
        m_isSelectingBoxSecondCorner = true;
        m_statusMessage = "Select box start: (" +
            std::to_string(cursor->x) + ", " +
            std::to_string(cursor->y) + ", " +
            std::to_string(cursor->z) + ") - click end corner";
    }
    else {
        m_selection.UpdateBox(*cursor);
        m_selection.CaptureBlocksInBox(m_voxelMap);
        m_isSelectingBoxSecondCorner = false;
        if (m_selection.HasSelectedBlocks()) {
            m_toolMode = VoxelToolMode::Move;
            m_statusMessage = "Selected " + std::to_string(m_selection.GetSelectedBlockCount()) +
                " block(s) -> Move mode (Left Drag to move)";
        }
        else {
            m_statusMessage = "No blocks in box";
        }
    }
}

void VoxelEditor3D::UpdateMoveToolDrag(bool canUseLeftMouse, bool leftDown) {
    if (!m_isDraggingMove) {
        return;
    }

    if (!canUseLeftMouse) {
        if (!leftDown) {
            m_isDraggingMove = false;
            m_moveDelta = { 0, 0, 0 };
            m_statusMessage = "Move cancelled";
        }
        return;
    }

    if (leftDown) {
        int mx = 0;
        int my = 0;
        GetMousePoint(&mx, &my);
        Ray3D ray = m_camera.ScreenToRay(mx, my);
        if (auto planeCoord = RaycastEditPlane(
                ray,
                m_moveDragPlaneY,
                m_voxelMap.GetVoxelSize(),
                m_renderOptions.gridHalfExtent)) {
            m_moveDelta = {
                planeCoord->x - m_moveStartCoord.x,
                planeCoord->y - m_moveStartCoord.y,
                planeCoord->z - m_moveStartCoord.z
            };
        }
        return;
    }

    // Left mouse released: commit move if delta is non-zero.
    m_isDraggingMove = false;
    VoxelCoord delta = m_moveDelta;
    m_moveDelta = { 0, 0, 0 };
    if (delta.x != 0 || delta.y != 0 || delta.z != 0) {
        MoveSelectedBlocks(delta);
    }
    else {
        m_statusMessage = "Move: drag to relocate selected blocks";
    }
}

void VoxelEditor3D::HandleFillToolClick() {
    auto cursor = GetCurrentGridCursorCoord(false);
    if (!cursor) {
        return;
    }

    if (!m_hasFillCornerA || m_hasFillCornerB) {
        m_fillCornerA = *cursor;
        m_fillCornerB = *cursor;
        m_hasFillCornerA = true;
        m_hasFillCornerB = false;
        m_statusMessage = "Fill corner A: (" +
            std::to_string(cursor->x) + ", " +
            std::to_string(cursor->y) + ", " +
            std::to_string(cursor->z) + ") - click corner B";
    }
    else {
        m_fillCornerB = *cursor;
        m_hasFillCornerB = true;
        if (m_fillAutoApplyOnSecondClick) {
            ApplyFill();
        }
        else {
            auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
            auto sz = bounds.GetSize();
            m_statusMessage = "Fill region ready (" +
                std::to_string(sz.x) + "x" + std::to_string(sz.y) + "x" + std::to_string(sz.z) +
                ") - press Enter or Apply Fill";
        }
    }
}

void VoxelEditor3D::HandlePasteToolClick() {
    auto cursor = GetCurrentGridCursorCoord(false);
    if (!cursor) {
        return;
    }
    PasteAt(*cursor);
}

VoxelBlock VoxelEditor3D::MakePlacementTemplateBlock(const VoxelCoord& coord) const {
    VoxelBlock block;
    block.coord = coord;

    const auto& defs = m_registry.GetAll();
    if (!defs.empty()) {
        size_t idx = std::min(m_selectedBlockIndex, defs.size() - 1);
        const BlockDefinition& def = defs[idx];
        block.blockId = def.id;
        block.modelPath = def.defaultModelPath;
        block.hasOrientation = def.hasOrientation;
        if (def.hasOrientation) {
            block.facing = m_placementFacing;
            block.quarterTurn = m_placementTurn;
        }
    }
    return block;
}

void VoxelEditor3D::PlaceBlockAt(const VoxelCoord& coord) {
    const auto& defs = m_registry.GetAll();
    if (defs.empty()) {
        return;
    }

    VoxelBlock block = MakePlacementTemplateBlock(coord);
    size_t idx = std::min(m_selectedBlockIndex, defs.size() - 1);
    const std::string displayName = defs[idx].displayName;

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Place " + displayName,
        m_voxelMap,
        { block },
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        SelectBlockAt(coord);
        m_statusMessage = "Placed " + displayName + " at (" +
            std::to_string(coord.x) + ", " +
            std::to_string(coord.y) + ", " +
            std::to_string(coord.z) + ")";
    }
}

bool VoxelEditor3D::RemoveBlockAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return false;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Delete Block",
        m_voxelMap,
        {},
        { coord });

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.RemoveBlock(coord);
        return true;
    }
    return false;
}

bool VoxelEditor3D::DeleteSelectedBlocks() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    std::vector<VoxelCoord> coords;
    coords.reserve(blocks.size());
    for (const auto& b : blocks) {
        coords.push_back(b.coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Delete " + std::to_string(coords.size()) + " Block(s)",
        m_voxelMap,
        {},
        coords);

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.Clear();
        m_isSelectingBoxSecondCorner = false;
        m_statusMessage = "Deleted " + std::to_string(coords.size()) + " selected block(s)";
        return true;
    }
    return false;
}

bool VoxelEditor3D::RotateBlockAt(const VoxelCoord& coord, bool clockwise) {
    auto existing = m_voxelMap.GetBlock(coord);
    if (!existing) {
        return false;
    }

    VoxelBlock rotated = *existing;
    if (clockwise) {
        RotateBlockClockwise(rotated.facing, rotated.quarterTurn);
    }
    else {
        RotateBlockCounterClockwise(rotated.facing, rotated.quarterTurn);
    }
    rotated.hasOrientation = true;

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        clockwise ? "Rotate Block +90" : "Rotate Block -90",
        m_voxelMap,
        { rotated },
        {});

    return m_history.Execute(std::move(cmd), m_voxelMap);
}

bool VoxelEditor3D::RotateSelectedBlocks(bool clockwise) {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    for (auto& b : blocks) {
        if (clockwise) {
            RotateBlockClockwise(b.facing, b.quarterTurn);
        }
        else {
            RotateBlockCounterClockwise(b.facing, b.quarterTurn);
        }
        b.hasOrientation = true;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        clockwise ? "Rotate Selected +90" : "Rotate Selected -90",
        m_voxelMap,
        blocks,
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_statusMessage = "Rotated " + std::to_string(blocks.size()) + " selected block(s)";
        return true;
    }
    return false;
}

bool VoxelEditor3D::MoveSelectedBlocks(const VoxelCoord& delta) {
    if (delta.x == 0 && delta.y == 0 && delta.z == 0) {
        return false;
    }

    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    std::vector<VoxelCoord> oldCoords;
    oldCoords.reserve(blocks.size());
    std::vector<VoxelBlock> movedBlocks;
    movedBlocks.reserve(blocks.size());

    for (const auto& b : blocks) {
        oldCoords.push_back(b.coord);
        VoxelBlock moved = b;
        moved.coord.x += delta.x;
        moved.coord.y += delta.y;
        moved.coord.z += delta.z;
        movedBlocks.push_back(std::move(moved));
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Move " + std::to_string(movedBlocks.size()) + " Block(s)",
        m_voxelMap,
        movedBlocks,
        oldCoords);

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        auto oldBox = m_selection.GetBoxBounds();
        m_selection.Clear();
        for (const auto& b : movedBlocks) {
            m_selection.AddBlock(b.coord);
        }
        if (oldBox) {
            m_selection.SetBox(
                { oldBox->min.x + delta.x, oldBox->min.y + delta.y, oldBox->min.z + delta.z },
                { oldBox->max.x + delta.x, oldBox->max.y + delta.y, oldBox->max.z + delta.z });
        }
        m_statusMessage = "Moved " + std::to_string(movedBlocks.size()) + " block(s) by (" +
            std::to_string(delta.x) + ", " +
            std::to_string(delta.y) + ", " +
            std::to_string(delta.z) + ")";
        return true;
    }
    return false;
}

void VoxelEditor3D::SelectBlockAt(const VoxelCoord& coord) {
    if (m_voxelMap.HasBlock(coord)) {
        m_selection.SelectSingle(coord);
        m_isSelectingBoxSecondCorner = false;
    }
}

void VoxelEditor3D::ToggleBlockSelectionAt(const VoxelCoord& coord) {
    if (m_voxelMap.HasBlock(coord)) {
        m_selection.ToggleBlock(coord);
        m_statusMessage = "Selected blocks: " + std::to_string(m_selection.GetSelectedBlockCount());
    }
}

void VoxelEditor3D::ClearSelection() {
    m_selection.Clear();
    m_isSelectingBoxSecondCorner = false;
    m_isDraggingMove = false;
    m_moveDelta = { 0, 0, 0 };
}

bool VoxelEditor3D::CopySelection() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        m_statusMessage = "Copy failed: no blocks selected";
        return false;
    }

    m_clipboard.CopyFrom(blocks);
    auto dims = m_clipboard.GetDimensions();
    m_statusMessage = "Copied " + std::to_string(blocks.size()) + " block(s) [" +
        std::to_string(dims.x) + "x" + std::to_string(dims.y) + "x" + std::to_string(dims.z) + "]";
    return true;
}

bool VoxelEditor3D::CutSelection() {
    if (!CopySelection()) {
        return false;
    }

    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    std::vector<VoxelCoord> coords;
    coords.reserve(blocks.size());
    for (const auto& b : blocks) {
        coords.push_back(b.coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Cut " + std::to_string(coords.size()) + " Block(s)",
        m_voxelMap,
        {},
        coords);

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.Clear();
        m_isSelectingBoxSecondCorner = false;
        m_statusMessage = "Cut " + std::to_string(coords.size()) + " block(s) to clipboard";
        return true;
    }
    return false;
}

bool VoxelEditor3D::EnterPasteMode() {
    if (m_clipboard.IsEmpty()) {
        m_statusMessage = "Paste failed: clipboard is empty";
        return false;
    }
    m_toolMode = VoxelToolMode::Paste;
    m_statusMessage = "Paste mode (" + std::to_string(m_clipboard.GetBlockCount()) +
        " blocks) - Left Click to place, R to rotate";
    return true;
}

bool VoxelEditor3D::PasteAt(const VoxelCoord& anchorCoord) {
    if (m_clipboard.IsEmpty()) {
        return false;
    }

    auto placed = m_clipboard.InstantiateAt(anchorCoord);
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Paste " + std::to_string(placed.size()) + " Block(s)",
        m_voxelMap,
        placed,
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.Clear();
        m_statusMessage = "Pasted " + std::to_string(placed.size()) + " block(s) at (" +
            std::to_string(anchorCoord.x) + ", " +
            std::to_string(anchorCoord.y) + ", " +
            std::to_string(anchorCoord.z) + ")";
        return true;
    }
    return false;
}

void VoxelEditor3D::RotateClipboard(bool clockwise) {
    if (m_clipboard.IsEmpty()) {
        return;
    }
    m_clipboard.RotateY(clockwise);
    auto dims = m_clipboard.GetDimensions();
    m_statusMessage = std::string(clockwise ? "Rotated clipboard +90 deg [" : "Rotated clipboard -90 deg [") +
        std::to_string(dims.x) + "x" + std::to_string(dims.y) + "x" + std::to_string(dims.z) + "]";
}

std::optional<VoxelBounds> VoxelEditor3D::GetActiveFillBounds() const {
    if (!m_hasFillCornerA) {
        return std::nullopt;
    }
    if (m_hasFillCornerB) {
        return VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
    }
    if (auto cursor = GetCurrentGridCursorCoord(false)) {
        return VoxelBounds::FromCorners(m_fillCornerA, *cursor);
    }
    return VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerA);
}

bool VoxelEditor3D::ApplyFill() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "Fill failed: set corners A and B first";
        return false;
    }

    VoxelBlock tmpl = MakePlacementTemplateBlock({});
    bool truncated = false;
    auto blocks = BuildFillBlocks(*bounds, m_fillShape, tmpl, &truncated);
    if (blocks.empty()) {
        return false;
    }

    std::string label = std::string("Fill ") + FillShapeToDisplayName(m_fillShape) +
        " (" + std::to_string(blocks.size()) + ")";

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        std::move(label),
        m_voxelMap,
        blocks,
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_statusMessage = "Filled " + std::to_string(blocks.size()) + " block(s) [" +
            FillShapeToDisplayName(m_fillShape) + "]";
        if (truncated) {
            m_statusMessage += " (capped at limit)";
        }
        return true;
    }
    m_statusMessage = "Fill: no blocks changed";
    return false;
}

bool VoxelEditor3D::ClearFillRegion() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "Clear region failed: set corners A and B first";
        return false;
    }

    std::vector<VoxelCoord> toRemove;
    for (const auto& block : m_voxelMap.GetAllBlocks()) {
        if (bounds->Contains(block.coord)) {
            toRemove.push_back(block.coord);
        }
    }

    if (toRemove.empty()) {
        m_statusMessage = "Clear region: no blocks in bounds";
        return false;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Clear Region (" + std::to_string(toRemove.size()) + ")",
        m_voxelMap,
        {},
        toRemove);

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = "Cleared " + std::to_string(toRemove.size()) + " block(s) in fill region";
        return true;
    }
    return false;
}

void VoxelEditor3D::SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB) {
    m_fillCornerA = cornerA;
    m_fillCornerB = cornerB;
    m_hasFillCornerA = true;
    m_hasFillCornerB = true;
}

void VoxelEditor3D::ResetFillCorners() {
    m_hasFillCornerA = false;
    m_hasFillCornerB = false;
}

void VoxelEditor3D::SetFillHasBothCorners(bool enabled) {
    m_hasFillCornerA = enabled;
    m_hasFillCornerB = enabled;
}

bool VoxelEditor3D::Undo() {
    if (!m_history.CanUndo()) {
        m_statusMessage = "Nothing to Undo";
        return false;
    }
    std::string label = m_history.GetUndoLabel();
    if (m_history.Undo(m_voxelMap)) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = "Undo: " + label;
        return true;
    }
    return false;
}

bool VoxelEditor3D::Redo() {
    if (!m_history.CanRedo()) {
        m_statusMessage = "Nothing to Redo";
        return false;
    }
    std::string label = m_history.GetRedoLabel();
    if (m_history.Redo(m_voxelMap)) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = "Redo: " + label;
        return true;
    }
    return false;
}

void VoxelEditor3D::PopulateDemoBlocks(bool recordHistory) {
    std::vector<VoxelBlock> demoBlocks;
    demoBlocks.reserve(28);

    // 5x5 floor of stone & grass
    for (int x = -2; x <= 2; ++x) {
        for (int z = -2; z <= 2; ++z) {
            VoxelBlock floor;
            floor.coord = { x, 0, z };
            floor.blockId = ((x + z) % 2 == 0) ? "stone" : "grass";
            demoBlocks.push_back(std::move(floor));
        }
    }

    // Oriented functional blocks on top (y = 1)
    VoxelBlock stairs;
    stairs.coord = { 0, 1, 0 };
    stairs.blockId = "stairs";
    stairs.hasOrientation = true;
    stairs.facing = BlockFacing::East;
    demoBlocks.push_back(std::move(stairs));

    VoxelBlock sw;
    sw.coord = { -1, 1, 1 };
    sw.blockId = "switch";
    sw.hasOrientation = true;
    sw.facing = BlockFacing::South;
    demoBlocks.push_back(std::move(sw));

    VoxelBlock spawner;
    spawner.coord = { 1, 1, -1 };
    spawner.blockId = "spawner";
    spawner.hasOrientation = true;
    spawner.facing = BlockFacing::Up;
    spawner.quarterTurn = BlockQuarterTurn::Deg90;
    demoBlocks.push_back(std::move(spawner));

    if (recordHistory) {
        std::vector<VoxelCoord> existingCoords;
        for (const auto& b : m_voxelMap.GetAllBlocks()) {
            existingCoords.push_back(b.coord);
        }
        auto cmd = VoxelBatchCommand::CreateFromMutations(
            "Populate Demo Scene",
            m_voxelMap,
            demoBlocks,
            existingCoords);
        m_history.Execute(std::move(cmd), m_voxelMap);
    }
    else {
        m_voxelMap.Clear();
        for (const auto& b : demoBlocks) {
            m_voxelMap.SetBlock(b);
        }
        m_history.Clear();
    }

    m_selection.Clear();
    m_statusMessage = "Populated demo voxel scene";
}

void VoxelEditor3D::ImportLegacy2DBlocks(const std::vector<BlockData>& legacyBlocks) {
    std::vector<VoxelCoord> existingCoords;
    for (const auto& b : m_voxelMap.GetAllBlocks()) {
        existingCoords.push_back(b.coord);
    }

    std::vector<VoxelBlock> imported;
    imported.reserve(legacyBlocks.size());
    for (const auto& b : legacyBlocks) {
        VoxelBlock vb;
        vb.coord = { b.gridX, b.layer, b.gridY };
        vb.blockId = b.spriteFilename;
        vb.facing = BlockFacing::North;
        vb.quarterTurn = BlockQuarterTurn::Deg0;
        vb.hasOrientation = false;
        imported.push_back(std::move(vb));
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Import 2D Map",
        m_voxelMap,
        imported,
        existingCoords);
    m_history.Execute(std::move(cmd), m_voxelMap);
    m_selection.Clear();
    m_statusMessage = "Imported " + std::to_string(m_voxelMap.GetBlockCount()) + " blocks from 2D map";
}

void VoxelEditor3D::ClearMap() {
    auto all = m_voxelMap.GetAllBlocks();
    if (all.empty()) {
        m_statusMessage = "Map is already empty";
        return;
    }

    std::vector<VoxelCoord> coords;
    coords.reserve(all.size());
    for (const auto& b : all) {
        coords.push_back(b.coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Clear Map",
        m_voxelMap,
        {},
        coords);

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.Clear();
        m_statusMessage = "Cleared 3D voxel map";
    }
}

bool VoxelEditor3D::SaveToJson(const std::string& path) {
    bool ok = MapJsonSerializer::SaveVoxelMap(path, m_voxelMap);
    m_statusMessage = ok ? ("Saved: " + path) : "Failed to save Voxel JSON";
    return ok;
}

bool VoxelEditor3D::LoadFromJson(const std::string& path) {
    bool ok = MapJsonSerializer::LoadVoxelMap(path, m_voxelMap);
    if (ok) {
        m_history.Clear();
        m_selection.Clear();
        m_statusMessage = "Loaded " + std::to_string(m_voxelMap.GetBlockCount()) + " blocks";
    }
    else {
        m_statusMessage = "Failed to load Voxel JSON";
    }
    return ok;
}

bool VoxelEditor3D::RegisterModelBlock(const std::string& path) {
    std::string err;
    auto loaded = m_modelCache.GetOrLoad(path, &err);
    if (!loaded) {
        m_statusMessage = "Model load failed: " + err;
        return false;
    }

    std::string stem = std::filesystem::path(path).stem().string();
    std::string blockId = "model_" + stem;
    m_registry.Register({ blockId, "Model: " + stem + " (Oriented)", { 230, 210, 140 }, true, path });
    m_selectedBlockIndex = m_registry.GetAll().size() - 1;
    m_statusMessage = "Registered model (" + std::to_string(loaded->totalTriangles) + " tris): " + stem;
    return true;
}

void VoxelEditor3D::ResetCameraAndSelection() {
    ClearSelection();
    m_camera.Reset();
    m_statusMessage = "Camera & selection reset";
}

void VoxelEditor3D::SetToolMode(VoxelToolMode mode) {
    if (mode == VoxelToolMode::Paste && m_clipboard.IsEmpty()) {
        m_statusMessage = "Clipboard is empty (copy blocks first with Ctrl+C)";
        return;
    }
    m_toolMode = mode;
    m_isSelectingBoxSecondCorner = false;
    m_isDraggingMove = false;
    m_moveDelta = { 0, 0, 0 };
    if (mode == VoxelToolMode::Move && !m_selection.HasSelectedBlocks() && !m_selection.HasBox()) {
        m_statusMessage = "Tool: Move (select blocks first with Select or Ctrl+Click)";
    }
    else {
        m_statusMessage = std::string("Tool: ") + ToolModeToDisplayName(mode);
    }
}

void VoxelEditor3D::SetSelectedBlockIndex(size_t idx) {
    const auto& defs = m_registry.GetAll();
    if (!defs.empty()) {
        m_selectedBlockIndex = std::min(idx, defs.size() - 1);
    }
}

void VoxelEditor3D::RenderScene(int /*screenWidth*/, int /*screenHeight*/) {
    m_camera.ApplyToDxLib();

    VoxelRenderer3D::Begin3DPass();

    const float voxelSize = m_voxelMap.GetVoxelSize();
    VoxelRenderer3D::DrawGrid(m_activeLayerY, voxelSize, m_renderOptions);
    VoxelRenderer3D::DrawVoxelMap(m_voxelMap, m_registry, m_modelCache, m_renderOptions);

    // 1. Selected blocks & selection range box
    if (m_selection.HasSelectedBlocks()) {
        VoxelRenderer3D::DrawSelectedBlocks(m_selection.GetSelectedCoords(), voxelSize);
    }

    if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA()) {
        auto cursor = GetCurrentGridCursorCoord(true);
        VoxelCoord endC = cursor ? *cursor : *m_selection.GetBoxAnchorA();
        VoxelBounds liveBox = VoxelBounds::FromCorners(*m_selection.GetBoxAnchorA(), endC);
        VoxelRenderer3D::DrawBoundsBox(liveBox, voxelSize, GetColor(255, 215, 70), true);
    }
    else if (auto boxBounds = m_selection.GetBoxBounds()) {
        VoxelRenderer3D::DrawBoundsBox(*boxBounds, voxelSize, GetColor(255, 190, 50), false);
    }

    // 2. Tool-specific 3D previews
    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        if (auto cursor = GetCurrentGridCursorCoord(false)) {
            auto ghostBlocks = m_clipboard.InstantiateAt(*cursor);
            VoxelRenderer3D::DrawGhostBlocks(ghostBlocks, m_registry, voxelSize, true);
        }
    }
    else if (m_toolMode == VoxelToolMode::Fill) {
        if (auto fillBounds = GetActiveFillBounds()) {
            VoxelRenderer3D::DrawBoundsBox(*fillBounds, voxelSize, GetColor(75, 215, 255), false);
            VoxelBlock tmpl = MakePlacementTemplateBlock({});
            auto previewBlocks = BuildFillBlocks(*fillBounds, m_fillShape, tmpl);
            VoxelRenderer3D::DrawGhostBlocks(previewBlocks, m_registry, voxelSize, false);
        }
        else if (m_hoverPlaceCoord) {
            VoxelRenderer3D::DrawHoverPreview(
                *m_hoverPlaceCoord,
                m_placementFacing,
                m_placementTurn,
                false,
                voxelSize,
                false);
        }
    }
    else if (m_toolMode == VoxelToolMode::Move) {
        if (m_isDraggingMove) {
            auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
            for (auto& b : blocks) {
                b.coord.x += m_moveDelta.x;
                b.coord.y += m_moveDelta.y;
                b.coord.z += m_moveDelta.z;
            }
            VoxelRenderer3D::DrawGhostBlocks(blocks, m_registry, voxelSize, true);
        }
        else if (auto cursor = GetCurrentGridCursorCoord(true)) {
            VoxelRenderer3D::DrawHoverPreview(
                *cursor,
                BlockFacing::North,
                BlockQuarterTurn::Deg0,
                false,
                voxelSize,
                false);
        }
    }
    else if (m_toolMode == VoxelToolMode::Select) {
        if (auto cursor = GetCurrentGridCursorCoord(true)) {
            VoxelRenderer3D::DrawHoverPreview(
                *cursor,
                BlockFacing::North,
                BlockQuarterTurn::Deg0,
                false,
                voxelSize,
                false);
        }
    }
    else {
        // Place mode hover preview
        if (m_isShiftHeld && m_hoverHit) {
            VoxelRenderer3D::DrawHoverPreview(
                m_hoverHit->hitCoord,
                BlockFacing::North,
                BlockQuarterTurn::Deg0,
                false,
                voxelSize,
                true);
        }
        else if (m_hoverPlaceCoord) {
            const auto& defs = m_registry.GetAll();
            bool hasOrient = (!defs.empty() && m_selectedBlockIndex < defs.size())
                ? defs[m_selectedBlockIndex].hasOrientation
                : false;

            VoxelRenderer3D::DrawHoverPreview(
                *m_hoverPlaceCoord,
                m_placementFacing,
                m_placementTurn,
                hasOrient,
                voxelSize,
                false);
        }
    }

    VoxelRenderer3D::End3DPass();
    VoxelEditorUI::RenderHudOverlay(*this);
}

void VoxelEditor3D::RenderUI(
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog,
    const std::function<void()>& onSwitchTo2D,
    const std::function<std::vector<BlockData>()>& getLegacy2DBlocks) {

    VoxelEditorUI::RenderToolsWindow(
        *this,
        screenWidth,
        screenHeight,
        openFileDialog,
        onSwitchTo2D,
        getLegacy2DBlocks);
}

} // namespace Core3D
