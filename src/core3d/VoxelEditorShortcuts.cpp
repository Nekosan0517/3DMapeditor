#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include <string>
#include <utility>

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

    // Orientation (WASD: A/D left/right, W/S up/down)
    auto applyOrientationStep = [&](BlockOrientStep step) {
        auto orientPlacement = [&]() {
            if (IsHorizontalFacing(m_placementFacing)) {
                m_lastHorizontalPlacementFacing = m_placementFacing;
            }
            StepBlockOrientation(m_placementFacing, m_placementTurn, step, m_lastHorizontalPlacementFacing);
            if (IsHorizontalFacing(m_placementFacing)) {
                m_lastHorizontalPlacementFacing = m_placementFacing;
            }
            m_statusMessage = std::string("Placement facing: ") +
                FacingToString(m_placementFacing) + " (" +
                std::to_string(QuarterTurnToDegrees(m_placementTurn)) + " deg)";
        };

        if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
            if (step == BlockOrientStep::Left) {
                RotateClipboard(false);
            }
            else if (step == BlockOrientStep::Right) {
                RotateClipboard(true);
            }
        }
        else if (m_toolMode == VoxelToolMode::Place || m_toolMode == VoxelToolMode::Fill) {
            // In placement modes, WASD always orients the block/fill being placed
            // rather than an underlying hovered or previously selected block.
            orientPlacement();
        }
        else if (m_selection.GetSelectedBlockCount() > 1) {
            RotateSelectedBlocks(step);
        }
        else if (m_rotateHoveredOnR && m_hoverHit) {
            if (RotateBlockAt(m_hoverHit->hitCoord, step)) {
                m_statusMessage = std::string("Rotated hovered block ") + OrientStepToString(step);
            }
        }
        else if (auto primary = m_selection.GetPrimaryCoord(); primary && m_voxelMap.HasBlock(*primary)) {
            if (RotateBlockAt(*primary, step)) {
                m_statusMessage = std::string("Rotated selected block ") + OrientStepToString(step);
            }
        }
        else {
            orientPlacement();
        }
    };

    constexpr std::pair<int, BlockOrientStep> kOrientKeys[] = {
        { KEY_INPUT_A, BlockOrientStep::Left },
        { KEY_INPUT_D, BlockOrientStep::Right },
        { KEY_INPUT_W, BlockOrientStep::Up },
        { KEY_INPUT_S, BlockOrientStep::Down },
    };
    for (const auto& [keyCode, step] : kOrientKeys) {
        if (IsKeyJustPressed(keyCode)) {
            applyOrientationStep(step);
        }
    }

    // Active Layer Y (Down / Up)
    if (IsKeyJustPressed(KEY_INPUT_DOWN)) {
        m_activeLayerY -= 1;
        if (m_isDraggingMove) {
            m_moveDragPlaneY -= 1;
        }
    }
    if (IsKeyJustPressed(KEY_INPUT_UP)) {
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
