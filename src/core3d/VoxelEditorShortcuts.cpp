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
        const bool clockwise = !m_isShiftHeld;
        auto rotatePlacement = [&]() {
            if (clockwise) {
                RotateBlockClockwise(m_placementFacing, m_placementTurn);
            }
            else {
                RotateBlockCounterClockwise(m_placementFacing, m_placementTurn);
            }
            m_statusMessage = std::string("Placement facing: ") +
                FacingToString(m_placementFacing) + " (" +
                std::to_string(QuarterTurnToDegrees(m_placementTurn)) + " deg)";
        };

        if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
            RotateClipboard(clockwise);
        }
        else if (m_toolMode == VoxelToolMode::Place || m_toolMode == VoxelToolMode::Fill) {
            // In placement modes, R always rotates the block/fill orientation being placed
            // rather than an underlying hovered or previously selected block.
            rotatePlacement();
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
            rotatePlacement();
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

} // namespace Core3D
