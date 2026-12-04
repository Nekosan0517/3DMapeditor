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
                m_statusMessage = "Selected block at " + FormatCoord(m_hoverHit->hitCoord);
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
        CommitStateChange("Select Box Start", nullptr, [&](VoxelEditorStateSnapshot& state) {
            VoxelSelection nextSel;
            nextSel.BeginBox(*cursor);
            state.selection = nextSel.CaptureSnapshot();
            state.isSelectingBoxSecondCorner = true;
            state.toolMode = VoxelToolMode::Select;
        });
        m_selectHoverEndCoord = *cursor;
        m_statusMessage = "Select box start: " + FormatCoord(*cursor) + " - click end corner";
    }
    else {
        CommitStateChange("Select Box", nullptr, [&](VoxelEditorStateSnapshot& state) {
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
            m_moveDelta = *planeCoord - m_moveStartCoord;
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
        m_statusMessage = "Move: drag to relocate selected blocks";
    }
}

void VoxelEditor3D::HandleFillToolClick() {
    if (m_fillStep == FillSelectionStep::Idle || m_fillStep == FillSelectionStep::Ready) {
        auto cursor = GetCurrentGridCursorCoord(false);
        if (!cursor) {
            return;
        }
        CommitStateChange("Fill: Set Origin", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::SelectPlaneXZ;
            state.fill.cornerA = *cursor;
            state.fill.cornerB = *cursor;
        });
        m_statusMessage = "Fill [1/3] Origin " + FormatCoord(*cursor) + " - click XZ plane on grid";
        return;
    }

    if (m_fillStep == FillSelectionStep::SelectPlaneXZ) {
        const VoxelCoord planeEnd = m_fillHoverPlaneCoord.value_or(m_fillCornerA);
        const bool useXY = ShouldUseXYVerticalPlane(m_camera);
        CommitStateChange("Fill: Set Plane XZ", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::SelectHeightY;
            state.fill.cornerB = { planeEnd.x, state.fill.cornerA.y, planeEnd.z };
            state.fill.verticalUseXY = useXY;
        });
        const auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
        const auto sz = bounds.GetSize();
        m_statusMessage = "Fill [2/3] Plane " + std::to_string(sz.x) + "x" + std::to_string(sz.z) +
            " - move vertically & click Height Y";
        return;
    }

    if (m_fillStep == FillSelectionStep::SelectHeightY) {
        const int targetY = m_fillHoverHeightY.value_or(m_fillCornerA.y);
        CommitStateChange("Fill: Set Height Y", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            state.fill.step = FillSelectionStep::Ready;
            state.fill.cornerB = { state.fill.cornerB.x, targetY, state.fill.cornerB.z };
        });
        if (m_fillAutoApplyOnConfirm) {
            ApplyFill();
        }
        else {
            const auto bounds = VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
            m_statusMessage = "Fill [3/3] Ready (" + FormatDimensions(bounds.GetSize()) +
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
