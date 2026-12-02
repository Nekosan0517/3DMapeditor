#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include <string>

namespace Core3D {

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

    // Reset / cancel active tool state with Escape
    if (IsKeyJustPressed(KEY_INPUT_ESCAPE)) {
        if (m_isDraggingMove) {
            CancelTransientToolStates();
            m_statusMessage = "Move cancelled";
        }
        else if (m_isSelectingBoxSecondCorner) {
            const auto beforeState = CaptureEditorStateSnapshot();
            auto afterState = beforeState;
            VoxelSelection nextSel;
            nextSel.RestoreSnapshot(beforeState.selection);
            nextSel.ClearBox();
            afterState.selection = nextSel.CaptureSnapshot();
            afterState.isSelectingBoxSecondCorner = false;
            ExecuteWithStateHistory("Cancel Select Box", nullptr, beforeState, afterState);
            m_statusMessage = "Select box cancelled";
        }
        else if (m_toolMode == VoxelToolMode::Fill && m_fillStep != FillSelectionStep::Idle) {
            ResetFillCorners(true);
        }
        else if (m_toolMode == VoxelToolMode::Paste) {
            SetToolMode(VoxelToolMode::Place);
        }
        else if (!m_selection.IsEmpty()) {
            ClearSelection(true);
            m_statusMessage = "Selection cleared";
        }
        else if (m_toolMode != VoxelToolMode::Place) {
            SetToolMode(VoxelToolMode::Place);
        }
        return;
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
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        VoxelSelection nextSel;
        nextSel.RestoreSnapshot(beforeState.selection);
        nextSel.BeginBox(*cursor);
        afterState.selection = nextSel.CaptureSnapshot();
        afterState.isSelectingBoxSecondCorner = true;
        afterState.toolMode = VoxelToolMode::Select;

        ExecuteWithStateHistory("Select Box Start", nullptr, beforeState, afterState);
        m_statusMessage = "Select box start: (" +
            std::to_string(cursor->x) + ", " +
            std::to_string(cursor->y) + ", " +
            std::to_string(cursor->z) + ") - click end corner";
    }
    else {
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        VoxelSelection nextSel;
        nextSel.RestoreSnapshot(beforeState.selection);
        nextSel.UpdateBox(*cursor);
        nextSel.CaptureBlocksInBox(m_voxelMap);
        afterState.selection = nextSel.CaptureSnapshot();
        afterState.isSelectingBoxSecondCorner = false;
        if (nextSel.HasSelectedBlocks()) {
            afterState.toolMode = VoxelToolMode::Move;
        }

        ExecuteWithStateHistory("Select Box", nullptr, beforeState, afterState);
        if (m_selection.HasSelectedBlocks()) {
            FocusCameraOnSelection();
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
    if (m_fillStep == FillSelectionStep::Idle || m_fillStep == FillSelectionStep::Ready) {
        auto cursor = GetCurrentGridCursorCoord(false);
        if (!cursor) {
            return;
        }
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.toolMode = VoxelToolMode::Fill;
        afterState.fill.step = FillSelectionStep::SelectPlaneXZ;
        afterState.fill.cornerA = *cursor;
        afterState.fill.cornerB = *cursor;

        ExecuteWithStateHistory("Fill: Set Origin", nullptr, beforeState, afterState);
        m_statusMessage = "Fill [1/3] Origin (" +
            std::to_string(cursor->x) + ", " +
            std::to_string(cursor->y) + ", " +
            std::to_string(cursor->z) + ") - click XZ plane on grid";
        return;
    }

    if (m_fillStep == FillSelectionStep::SelectPlaneXZ) {
        const VoxelCoord planeEnd = m_fillHoverPlaneCoord.value_or(m_fillCornerA);
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.toolMode = VoxelToolMode::Fill;
        afterState.fill.step = FillSelectionStep::SelectHeightY;
        afterState.fill.cornerB = { planeEnd.x, beforeState.fill.cornerA.y, planeEnd.z };
        afterState.fill.verticalUseXY = ShouldUseXYVerticalPlane(m_camera);

        ExecuteWithStateHistory("Fill: Set Plane XZ", nullptr, beforeState, afterState);
        const auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
        const auto sz = bounds.GetSize();
        m_statusMessage = "Fill [2/3] Plane " + std::to_string(sz.x) + "x" + std::to_string(sz.z) +
            " - move vertically & click Height Y";
        return;
    }

    if (m_fillStep == FillSelectionStep::SelectHeightY) {
        const int targetY = m_fillHoverHeightY.value_or(m_fillCornerA.y);
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.toolMode = VoxelToolMode::Fill;
        afterState.fill.step = FillSelectionStep::Ready;
        afterState.fill.cornerB = { beforeState.fill.cornerB.x, targetY, beforeState.fill.cornerB.z };

        ExecuteWithStateHistory("Fill: Set Height Y", nullptr, beforeState, afterState);
        if (m_fillAutoApplyOnConfirm) {
            ApplyFill();
        }
        else {
            const auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
            const auto sz = bounds.GetSize();
            m_statusMessage = "Fill [3/3] Ready (" +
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

} // namespace Core3D
