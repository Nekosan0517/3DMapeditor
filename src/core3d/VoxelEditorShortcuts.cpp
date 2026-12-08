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

    // Tool switching: 1 = Place, 2 = Select, 3 = RangeSelect, 4 = Fill, 5 = Move, 6 = Rotate
    if (IsKeyJustPressed(KEY_INPUT_1)) {
        SetToolMode(VoxelToolMode::Place);
    }
    if (IsKeyJustPressed(KEY_INPUT_2)) {
        SetToolMode(VoxelToolMode::Select);
    }
    if (IsKeyJustPressed(KEY_INPUT_3)) {
        SetToolMode(VoxelToolMode::RangeSelect);
    }
    if (IsKeyJustPressed(KEY_INPUT_4)) {
        SetToolMode(VoxelToolMode::Fill);
    }
    if (IsKeyJustPressed(KEY_INPUT_5)) {
        SetToolMode(VoxelToolMode::Move);
    }
    if (IsKeyJustPressed(KEY_INPUT_6)) {
        SetToolMode(VoxelToolMode::Rotate);
    }

    // Toggle 3D XYZ 90-degree rotation gizmo with R
    if (IsKeyJustPressed(KEY_INPUT_R)) {
        ToggleRotateGizmo();
        return;
    }

    // Reset / cancel active tool state with Escape
    if (IsKeyJustPressed(KEY_INPUT_ESCAPE)) {
        if (m_rotateGizmo.isDragging) {
            m_rotateGizmo.CancelDrag();
            m_rotatePreviewBaseBlocks.clear();
            m_statusMessage = "回転をキャンセルしました";
        }
        else if (m_rotateGizmo.overlayActive) {
            CloseRotateGizmo();
            m_statusMessage = "回転ギズモを閉じました";
        }
        else if (m_isDraggingMove) {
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
        else if (m_toolMode == VoxelToolMode::Fill && m_fillStep != FillSelectionStep::Idle) {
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
        return;
    }

    // Confirm Fill with Enter
    if (m_toolMode == VoxelToolMode::Fill && IsKeyJustPressed(KEY_INPUT_RETURN)) {
        ApplyFill();
    }

    if (m_colorPaintMode && IsKeyJustPressed(KEY_INPUT_I)) {
        PickColorFromHoveredOrSelected();
    }

    // Orientation (WASD: A/D left/right, W/S up/down)
    auto applyOrientationStep = [&](BlockOrientStep step) {
        if (m_colorPaintMode) {
            if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
                if (step == BlockOrientStep::Left) {
                    RotateClipboard(false);
                }
                else if (step == BlockOrientStep::Right) {
                    RotateClipboard(true);
                }
            }
            return;
        }
        auto orientPlacement = [&]() {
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

        if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
            if (step == BlockOrientStep::Left) {
                RotateClipboard(false);
            }
            else if (step == BlockOrientStep::Right) {
                RotateClipboard(true);
            }
        }
        else if (m_toolMode == VoxelToolMode::Select) {
            m_selection.PruneMissingBlocks(m_voxelMap);
            if (m_selection.GetSelectedBlockCount() > 1) {
                RotateSelectedBlocks(step);
            }
            else if (auto primary = m_selection.GetPrimaryCoord(); primary && m_voxelMap.HasBlock(*primary)) {
                if (RotateBlockAt(*primary, step)) {
                    m_statusMessage = std::string("選択ブロックを回転 (") + OrientStepToString(step) + ")";
                }
            }
            else if (m_rotateHoveredOnR && m_hoverHit) {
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
        m_activeLayerY = ClampLayerY(m_activeLayerY - 1);
        if (m_isDraggingMove) {
            m_moveDragPlaneY = ClampLayerY(m_moveDragPlaneY - 1);
        }
    }
    if (IsKeyJustPressed(KEY_INPUT_UP)) {
        m_activeLayerY = ClampLayerY(m_activeLayerY + 1);
        if (m_isDraggingMove) {
            m_moveDragPlaneY = ClampLayerY(m_moveDragPlaneY + 1);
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
                m_statusMessage = "指したブロックを削除しました";
            }
        }
    }
}

} // namespace Core3D
