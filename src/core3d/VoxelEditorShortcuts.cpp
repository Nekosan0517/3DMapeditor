#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/VoxelOrientation.h"
#include <string>
#include <utility>

namespace Core3D {

bool VoxelEditor3D::HandleCtrlShortcuts() {
    if (!m_input.IsCtrlHeld()) {
        return false;
    }
    if (m_input.IsKeyJustPressed(KEY_INPUT_Z)) {
        if (m_input.IsShiftHeld()) {
            Redo();
        }
        else {
            Undo();
        }
    }
    else if (m_input.IsKeyJustPressed(KEY_INPUT_Y)) {
        Redo();
    }
    else if (m_input.IsKeyJustPressed(KEY_INPUT_C)) {
        CopySelection();
    }
    else if (m_input.IsKeyJustPressed(KEY_INPUT_X)) {
        CutSelection();
    }
    else if (m_input.IsKeyJustPressed(KEY_INPUT_V)) {
        EnterPasteMode();
    }
    return true;
}

void VoxelEditor3D::HandleEscapeCancel() {
    if (m_rotateOverlay.gizmo.isDragging) {
        CancelRotateGizmoDrag();
        m_statusMessage = "回転をキャンセルしました";
    }
    else if (m_rotateOverlay.active) {
        CloseRotateGizmo();
        m_statusMessage = "回転ギズモを閉じました";
    }
    else if (m_moveTool.isDragging) {
        CancelTransientToolStates();
        m_statusMessage = "移動をキャンセルしました";
    }
    else if (m_isSelectingBoxSecondCorner) {
        CommitStateChange("範囲選択取消", nullptr, [](VoxelEditorStateSnapshot& state) {
            ModifySelectionSnapshot(state.selection, [](VoxelSelection& sel) {
                sel.ClearBox();
            });
            state.isSelectingBoxSecondCorner = false;
        });
        m_statusMessage = "範囲選択をキャンセルしました";
    }
    else if (m_toolMode == VoxelToolMode::Fill && m_fillTool.state.step != FillSelectionStep::Idle) {
        ResetFillCorners(true);
    }
    else if (m_toolMode == VoxelToolMode::Paste) {
        SetToolMode(VoxelToolMode::Place);
    }
    else if (!m_selection.IsEmpty()) {
        ClearSelection(true);
        m_statusMessage = "選択を解除しました";
    }
    else if (m_toolMode != VoxelToolMode::Place) {
        SetToolMode(VoxelToolMode::Place);
    }
}

void VoxelEditor3D::ApplyOrientationStep(BlockOrientStep step) {
    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        if (step == BlockOrientStep::Left) {
            RotateClipboard(false);
        }
        else if (step == BlockOrientStep::Right) {
            RotateClipboard(true);
        }
        return;
    }
    if (m_colorPaintMode) {
        return;
    }

    auto orientPlacement = [&]() {
        if (!IsSelectedBlockOrientable()) {
            m_statusMessage = "選択中のブロックは向き変更に非対応です";
            return;
        }
        if (IsHorizontalFacing(m_placementFacing)) {
            m_lastHorizontalPlacementFacing = m_placementFacing;
        }
        StepBlockOrientation(m_placementFacing, m_placementTurn, step, m_lastHorizontalPlacementFacing);
        if (IsHorizontalFacing(m_placementFacing)) {
            m_lastHorizontalPlacementFacing = m_placementFacing;
        }
        m_statusMessage = std::string("配置向き: ") +
            FacingToDisplayName(m_placementFacing) + " (" +
            std::to_string(QuarterTurnToDegrees(m_placementTurn)) + "°)";
    };

    if (m_toolMode == VoxelToolMode::Select) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        if (m_selection.GetSelectedBlockCount() > 1) {
            RotateSelectedBlocks(step);
        }
        else if (auto primary = m_selection.GetPrimaryCoord(); primary && m_voxelMap.HasBlock(*primary)) {
            if (RotateBlockAt(*primary, step)) {
                m_statusMessage = std::string("選択ブロックを回転 (") + OrientStepToString(step) + ")";
            }
        }
        else if (m_rotateHoveredOnWasd && m_hoverHit) {
            if (RotateBlockAt(m_hoverHit->hitCoord, step)) {
                m_statusMessage = std::string("指したブロックを回転 (") + OrientStepToString(step) + ")";
            }
        }
        else {
            orientPlacement();
        }
    }
    else {
        // Outside Select mode (Place / RangeSelect / Fill / Move), never rotate already-placed blocks.
        orientPlacement();
    }
}

void VoxelEditor3D::HandleKeyboardShortcuts() {
    if (HandleCtrlShortcuts()) {
        return;
    }
    if (m_input.IsAltHeld()) {
        return;
    }

    constexpr std::pair<int, VoxelToolMode> kToolKeys[] = {
        { KEY_INPUT_1, VoxelToolMode::Place },
        { KEY_INPUT_2, VoxelToolMode::Select },
        { KEY_INPUT_3, VoxelToolMode::RangeSelect },
        { KEY_INPUT_4, VoxelToolMode::Fill },
        { KEY_INPUT_5, VoxelToolMode::Move },
        { KEY_INPUT_6, VoxelToolMode::Rotate },
    };
    for (const auto& [keyCode, mode] : kToolKeys) {
        if (m_input.IsKeyJustPressed(keyCode)) {
            SetToolMode(mode);
        }
    }

    if (m_input.IsKeyJustPressed(KEY_INPUT_R)) {
        ToggleRotateGizmo();
        return;
    }

    if (m_input.IsKeyJustPressed(KEY_INPUT_ESCAPE)) {
        HandleEscapeCancel();
        return;
    }

    if (m_toolMode == VoxelToolMode::Fill && m_input.IsKeyJustPressed(KEY_INPUT_RETURN)) {
        ApplyFill();
    }

    if (m_colorPaintMode && m_input.IsKeyJustPressed(KEY_INPUT_I)) {
        PickColorFromHoveredOrSelected();
    }

    constexpr std::pair<int, BlockOrientStep> kOrientKeys[] = {
        { KEY_INPUT_A, BlockOrientStep::Left },
        { KEY_INPUT_D, BlockOrientStep::Right },
        { KEY_INPUT_W, BlockOrientStep::Up },
        { KEY_INPUT_S, BlockOrientStep::Down },
    };
    for (const auto& [keyCode, step] : kOrientKeys) {
        if (m_input.IsKeyJustPressed(keyCode)) {
            ApplyOrientationStep(step);
        }
    }

    if (m_input.IsKeyJustPressed(KEY_INPUT_DOWN)) {
        SetActiveLayerY(m_activeLayerY - 1);
        if (m_moveTool.isDragging) {
            m_moveTool.dragPlaneY = ClampLayerY(m_moveTool.dragPlaneY - 1);
        }
    }
    if (m_input.IsKeyJustPressed(KEY_INPUT_UP)) {
        SetActiveLayerY(m_activeLayerY + 1);
        if (m_moveTool.isDragging) {
            m_moveTool.dragPlaneY = ClampLayerY(m_moveTool.dragPlaneY + 1);
        }
    }

    if (m_input.IsKeyJustPressed(KEY_INPUT_C)) {
        ResetCameraAndSelection();
    }

    if (m_input.IsKeyJustPressed(KEY_INPUT_X) ||
        m_input.IsKeyJustPressed(KEY_INPUT_DELETE) ||
        m_input.IsKeyJustPressed(KEY_INPUT_BACK)) {
        if (!DeleteSelectedBlocks()) {
            if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
                m_statusMessage = "指したブロックを削除しました";
            }
        }
    }
}

} // namespace Core3D
