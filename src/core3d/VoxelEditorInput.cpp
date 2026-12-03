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
            if (!m_selection.HasSelectedBlocks()) {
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
            m_statusMessage = "Dragging selection... (release Left Mouse to place, Down/Up for Y)";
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
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        VoxelSelection nextSel;
        nextSel.BeginBox(*cursor);
        afterState.selection = nextSel.CaptureSnapshot();
        afterState.isSelectingBoxSecondCorner = true;
        afterState.toolMode = VoxelToolMode::Select;

        ExecuteWithStateHistory("Select Box Start", nullptr, beforeState, afterState);
        m_selectHoverEndCoord = *cursor;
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
        m_selectHoverEndCoord.reset();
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
