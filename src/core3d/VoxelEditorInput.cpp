#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include <string>

namespace Core3D {

void VoxelEditor3D::HandleMouseActions() {
    if (!IsLeftMouseJustPressed()) {
        return;
    }

    // Alt+Click in color paint mode picks color (eyedropper).
    if (m_colorPaintMode && m_isAltHeld) {
        PickColorFromHoveredOrSelected();
        return;
    }

    // Active 3D rotation gizmo rings take priority over underlying tool clicks.
    if (TryHandleRotateGizmoMousePress()) {
        return;
    }

    switch (m_toolMode) {
        case VoxelToolMode::Place:       HandlePlaceToolClick();       break;
        case VoxelToolMode::Select:      HandleSelectToolClick();      break;
        case VoxelToolMode::RangeSelect: HandleRangeSelectToolClick(); break;
        case VoxelToolMode::Fill:        HandleFillToolClick();        break;
        case VoxelToolMode::Move: {
            m_selection.PruneMissingBlocks(m_voxelMap);
            if (!m_selection.HasSelectedBlocks()) {
                m_statusMessage = "移動: ブロックが未選択です (選択 / 範囲選択ツールで選択)";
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
            m_statusMessage = "移動ドラッグ中... (左クリックを離して確定 / ↑↓で高さ変更)";
            break;
        }
        case VoxelToolMode::Rotate: HandleRotateToolClick(); break;
        case VoxelToolMode::Paste:  HandlePasteToolClick();  break;
    }
}

void VoxelEditor3D::HandlePlaceToolClick() {
    if (m_isShiftHeld) {
        if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
            m_statusMessage = "ブロックを削除しました";
        }
        return;
    }

    if (m_hoverPlaceCoord) {
        PlaceBlockAt(*m_hoverPlaceCoord);
    }
}

void VoxelEditor3D::HandleSelectToolClick() {
    if (m_hoverHit) {
        if (m_isShiftHeld) {
            ToggleBlockSelectionAt(m_hoverHit->hitCoord);
        }
        else {
            SelectBlockAt(m_hoverHit->hitCoord);
            m_statusMessage = FormatCoord(m_hoverHit->hitCoord) + " を選択";
        }
    }
    else if (!m_isShiftHeld) {
        ClearSelection();
        m_statusMessage = "選択を解除しました";
    }
}

void VoxelEditor3D::HandleRangeSelectToolClick() {
    auto cursor = GetCurrentGridCursorCoord(true);
    if (!cursor && m_isSelectingBoxSecondCorner) {
        cursor = m_selectHoverEndCoord;
    }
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
        CommitStateChange("範囲選択開始", nullptr, [&](VoxelEditorStateSnapshot& state) {
            VoxelSelection nextSel;
            nextSel.BeginBox(*cursor);
            state.selection = nextSel.CaptureSnapshot();
            state.isSelectingBoxSecondCorner = true;
            state.toolMode = VoxelToolMode::RangeSelect;
        });
        m_selectHoverEndCoord = *cursor;
        m_statusMessage = "範囲選択開始: " + FormatCoord(*cursor) + " - 終点をクリック";
    }
    else {
        CommitStateChange("範囲選択", nullptr, [&](VoxelEditorStateSnapshot& state) {
            bool hasBlocks = false;
            ModifySelectionSnapshot(state.selection, [&](VoxelSelection& sel) {
                sel.UpdateBox(*cursor);
                sel.CaptureBlocksInBox(m_voxelMap);
                hasBlocks = sel.HasSelectedBlocks();
            });
            state.isSelectingBoxSecondCorner = false;
            if (hasBlocks) {
                state.toolMode = VoxelToolMode::Move;
            }
        });
        m_selectHoverEndCoord.reset();
        if (m_selection.HasSelectedBlocks()) {
            FocusCameraOnSelection();
            m_statusMessage = std::to_string(m_selection.GetSelectedBlockCount()) +
                " 個を選択 → 移動モード (左ドラッグで移動)";
        }
        else {
            m_statusMessage = "範囲内にブロックがありません";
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
            m_statusMessage = "移動をキャンセルしました";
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
            m_moveDelta = ClampMoveDeltaToEditBounds(*planeCoord - m_moveStartCoord);
        }
        return;
    }

    // Left mouse released: commit move if delta is non-zero.
    m_isDraggingMove = false;
    VoxelCoord delta = m_moveDelta;
    m_moveDelta = { 0, 0, 0 };
    if (!delta.IsZero()) {
        MoveSelectedBlocks(delta);
    }
    else {
        m_statusMessage = "移動: 選択ブロックを左ドラッグで移動";
    }
}

void VoxelEditor3D::HandleFillToolClick() {
    if (m_fillStep == FillSelectionStep::Idle || m_fillStep == FillSelectionStep::Ready) {
        auto cursor = GetCurrentGridCursorCoord(false);
        if (!cursor) {
            return;
        }
        CommitStateChange("一括配置: 起点設定", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::SelectPlaneXZ;
            state.fill.cornerA = *cursor;
            state.fill.cornerB = *cursor;
        });
        m_statusMessage = "一括配置 [1/3] 起点 " + FormatCoord(*cursor) + " - XZ範囲をクリック";
        return;
    }

    if (m_fillStep == FillSelectionStep::SelectPlaneXZ) {
        const VoxelCoord planeEnd = m_fillHoverPlaneCoord.value_or(m_fillCornerA);
        const bool useXY = ShouldUseXYVerticalPlane(m_camera);
        CommitStateChange("一括配置: XZ範囲設定", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::SelectHeightY;
            state.fill.cornerB = { planeEnd.x, state.fill.cornerA.y, planeEnd.z };
            state.fill.verticalUseXY = useXY;
        });
        const auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
        const auto sz = bounds.GetSize();
        m_statusMessage = "一括配置 [2/3] 平面 " + std::to_string(sz.x) + "x" + std::to_string(sz.z) +
            " - 上下に動かして高さYをクリック";
        return;
    }

    if (m_fillStep == FillSelectionStep::SelectHeightY) {
        const int targetY = m_fillHoverHeightY.value_or(m_fillCornerA.y);
        CommitStateChange("一括配置: 高さY設定", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::Ready;
            state.fill.cornerB = { state.fill.cornerB.x, targetY, state.fill.cornerB.z };
        });
        if (m_fillAutoApplyOnConfirm) {
            ApplyFill();
        }
        else {
            const auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
            m_statusMessage = "一括配置 [3/3] 準備完了 (" + FormatDimensions(bounds.GetSize()) +
                ") - Enter または 一括配置 で実行";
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
