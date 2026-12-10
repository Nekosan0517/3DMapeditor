#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include <algorithm>
#include <string>

namespace Core3D {

void VoxelEditor3D::HandleMouseActions() {
    if (!m_input.IsLeftMouseJustPressed()) {
        return;
    }

    // Alt+Click in color paint mode picks color (eyedropper).
    if (m_colorPaintMode && m_input.IsAltHeld()) {
        PickColorFromHoveredOrSelected();
        return;
    }

    // Active 3D rotation gizmo rings take priority over underlying tool clicks.
    if (TryHandleRotateGizmoMousePress()) {
        return;
    }

    switch (m_toolMode) {
        case VoxelToolMode::Place:       HandlePlaceToolClick(); break;
        case VoxelToolMode::Select:      HandleBlockSelectClick(""); break;
        case VoxelToolMode::RangeSelect: HandleRangeSelectToolClick(); break;
        case VoxelToolMode::Fill:        HandleFillToolClick(); break;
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
            m_moveTool.isDragging = true;
            m_moveTool.startCoord = *cursor;
            m_moveTool.dragPlaneY = cursor->y;
            m_moveTool.delta = { 0, 0, 0 };
            m_statusMessage = "移動ドラッグ中... (左クリックを離して確定 / ↑↓で高さ変更)";
            break;
        }
        case VoxelToolMode::Rotate: HandleBlockSelectClick(" (リングをドラッグで90°回転)"); break;
        case VoxelToolMode::Paste:  HandlePasteToolClick(); break;
    }
}

void VoxelEditor3D::HandlePlaceToolClick() {
    if (m_input.IsShiftHeld()) {
        if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
            m_statusMessage = "ブロックを削除しました";
        }
        return;
    }

    if (m_hoverPlaceCoord) {
        PlaceBlockAt(*m_hoverPlaceCoord);
    }
}

void VoxelEditor3D::HandleBlockSelectClick(const char* selectSuffix) {
    if (m_hoverHit) {
        if (m_input.IsShiftHeld()) {
            ToggleBlockSelectionAt(m_hoverHit->hitCoord);
        }
        else {
            SelectBlockAt(m_hoverHit->hitCoord);
            m_statusMessage = FormatCoord(m_hoverHit->hitCoord) + " を選択";
            if (selectSuffix && selectSuffix[0] != '\0') {
                m_statusMessage += selectSuffix;
            }
        }
    }
    else if (!m_input.IsShiftHeld() && !m_selection.IsEmpty()) {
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

    if (m_input.IsShiftHeld()) {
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

void VoxelEditor3D::UpdateMoveToolDrag() {
    if (!m_moveTool.isDragging) {
        return;
    }

    if (m_input.IsLeftMouseDown()) {
        if (!m_input.CanContinueLeftDrag()) {
            ResetMoveDragState();
            m_statusMessage = "移動をキャンセルしました";
            return;
        }

        const Ray3D ray = m_camera.ScreenToRay(m_input.GetMouseX(), m_input.GetMouseY());
        if (auto planeCoord = RaycastHorizontalPlaneAtOrigin(
                ray,
                { m_moveTool.startCoord.x, m_moveTool.dragPlaneY, m_moveTool.startCoord.z },
                m_voxelMap.GetVoxelSize(),
                (std::max)(m_gridOptions.gridHalfExtent, 1024))) {
            m_moveTool.delta = ClampMoveDeltaToEditBounds(*planeCoord - m_moveTool.startCoord);
        }
        return;
    }

    // Left mouse released: commit move if delta is non-zero.
    const VoxelCoord delta = m_moveTool.delta;
    ResetMoveDragState();
    if (!delta.IsZero()) {
        MoveSelectedBlocks(delta);
    }
    else {
        m_statusMessage = "移動: 選択ブロックを左ドラッグで移動";
    }
}

void VoxelEditor3D::HandleFillToolClick() {
    if (m_fillTool.state.step == FillSelectionStep::Idle ||
        m_fillTool.state.step == FillSelectionStep::Ready) {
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

    if (m_fillTool.state.step == FillSelectionStep::SelectPlaneXZ) {
        const VoxelCoord planeEnd = m_fillTool.hoverPlaneCoord.value_or(m_fillTool.state.cornerA);
        const bool useXY = ShouldUseXYVerticalPlane(m_camera);
        CommitStateChange("一括配置: XZ範囲設定", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::SelectHeightY;
            state.fill.cornerB = { planeEnd.x, state.fill.cornerA.y, planeEnd.z };
            state.fill.verticalUseXY = useXY;
        });
        const auto bounds = VoxelBounds::FromCorners(m_fillTool.state.cornerA, m_fillTool.state.cornerB);
        const auto sz = bounds.GetSize();
        m_statusMessage = "一括配置 [2/3] 平面 " + std::to_string(sz.x) + "x" + std::to_string(sz.z) +
            " - 上下に動かして高さYをクリック";
        return;
    }

    if (m_fillTool.state.step == FillSelectionStep::SelectHeightY) {
        const int targetY = m_fillTool.hoverHeightY.value_or(m_fillTool.state.cornerA.y);
        CommitStateChange("一括配置: 高さY設定", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::Ready;
            state.fill.cornerB = { state.fill.cornerB.x, targetY, state.fill.cornerB.z };
        });
        if (m_fillTool.autoApplyOnConfirm) {
            ApplyFill();
        }
        else {
            const auto bounds = VoxelBounds::FromCorners(m_fillTool.state.cornerA, m_fillTool.state.cornerB);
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
