#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/VoxelEditorUI.h"
#include "core3d/VoxelGridRenderer.h"

namespace Core3D {

void VoxelEditor3D::RenderScene(int /*screenWidth*/, int /*screenHeight*/) {
    m_camera.ApplyToDxLib();

    VoxelRenderer3D::Begin3DPass();

    const float voxelSize = m_voxelMap.GetVoxelSize();
    VoxelRenderer3D::DrawVoxelMap(m_voxelMap, m_registry, m_modelCache, m_renderOptions);

    if (m_renderOptions.showGrid) {
        if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectPlaneXZ) {
            VoxelGridRenderer::DrawFillOriginGrid(m_fillCornerA, voxelSize, m_renderOptions.gridHalfExtent);
        }
        else if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectHeightY) {
            const int previewY = m_fillHoverHeightY.value_or(m_fillCornerA.y);
            VoxelGridRenderer::DrawFillVerticalGrid(
                m_fillCornerA,
                m_fillCornerB,
                previewY,
                m_fillVerticalUseXY,
                voxelSize,
                m_renderOptions.gridHalfExtent);
        }
        else {
            VoxelGridRenderer::DrawGrid(m_activeLayerY, voxelSize, m_renderOptions.gridHalfExtent);
        }
    }

    // 1. Selected blocks highlight
    if (m_selection.HasSelectedBlocks()) {
        VoxelRenderer3D::DrawSelectedBlocks(m_selection.GetSelectedCoords(), voxelSize);
    }

    // 2. Tool-specific 3D previews
    const auto& defs = m_registry.GetAll();
    const bool selectedHasOrientation =
        (!defs.empty() && m_selectedBlockIndex < defs.size())
            ? defs[m_selectedBlockIndex].hasOrientation
            : false;

    std::optional<VoxelCoord> liveSelectEndCoord;
    if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA()) {
        if (auto cursor = GetCurrentGridCursorCoord(true)) {
            liveSelectEndCoord = *cursor;
        }
        else if (m_selectHoverEndCoord) {
            liveSelectEndCoord = *m_selectHoverEndCoord;
        }
        else {
            liveSelectEndCoord = *m_selection.GetBoxAnchorA();
        }
    }

    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        if (auto cursor = GetCurrentGridCursorCoord(false)) {
            auto ghostBlocks = m_clipboard.InstantiateAt(*cursor);
            VoxelRenderer3D::DrawGhostBlocks(ghostBlocks, m_registry, voxelSize, true);
        }
    }
    else if (m_isCtrlHeld && m_toolMode != VoxelToolMode::Paste && !m_isDraggingMove) {
        if (m_hoverHit) {
            VoxelRenderer3D::DrawHoverPreview(
                m_hoverHit->hitCoord,
                BlockFacing::North,
                BlockQuarterTurn::Deg0,
                false,
                voxelSize,
                HoverPreviewMode::Select);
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
                selectedHasOrientation,
                voxelSize,
                HoverPreviewMode::Normal);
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
                HoverPreviewMode::Normal);
        }
    }
    else if (m_toolMode == VoxelToolMode::Select) {
        if (m_isShiftHeld) {
            if (m_hoverHit) {
                VoxelRenderer3D::DrawHoverPreview(
                    m_hoverHit->hitCoord,
                    BlockFacing::North,
                    BlockQuarterTurn::Deg0,
                    false,
                    voxelSize,
                    HoverPreviewMode::Select);
            }
        }
        else if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA() && liveSelectEndCoord) {
            if (*liveSelectEndCoord != *m_selection.GetBoxAnchorA()) {
                VoxelRenderer3D::DrawHoverPreview(
                    *m_selection.GetBoxAnchorA(),
                    BlockFacing::North,
                    BlockQuarterTurn::Deg0,
                    false,
                    voxelSize,
                    HoverPreviewMode::Select);
            }
            VoxelRenderer3D::DrawHoverPreview(
                *liveSelectEndCoord,
                BlockFacing::North,
                BlockQuarterTurn::Deg0,
                false,
                voxelSize,
                HoverPreviewMode::Normal);
        }
        else if (auto cursor = GetCurrentGridCursorCoord(true)) {
            VoxelRenderer3D::DrawHoverPreview(
                *cursor,
                BlockFacing::North,
                BlockQuarterTurn::Deg0,
                false,
                voxelSize,
                HoverPreviewMode::Normal);
        }
    }
    else {
        // Place mode hover preview
        if (m_isShiftHeld) {
            if (m_hoverHit) {
                VoxelRenderer3D::DrawHoverPreview(
                    m_hoverHit->hitCoord,
                    BlockFacing::North,
                    BlockQuarterTurn::Deg0,
                    false,
                    voxelSize,
                    HoverPreviewMode::Delete);
            }
        }
        else if (m_hoverPlaceCoord) {
            VoxelRenderer3D::DrawHoverPreview(
                *m_hoverPlaceCoord,
                m_placementFacing,
                m_placementTurn,
                selectedHasOrientation,
                voxelSize,
                HoverPreviewMode::Normal);
        }
    }

    // 3. Selection / Move range box (drawn after interior cursors and ghosts so translucent overlay composites cleanly)
    if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA() && liveSelectEndCoord) {
        VoxelBounds liveBox = VoxelBounds::FromCorners(*m_selection.GetBoxAnchorA(), *liveSelectEndCoord);
        VoxelRenderer3D::DrawBoundsBox(liveBox, voxelSize, GetColor(255, 215, 70), true);
    }
    else if (m_toolMode == VoxelToolMode::Move && m_isDraggingMove) {
        auto baseBounds = m_selection.GetBoxBounds();
        if (!baseBounds) {
            baseBounds = m_selection.GetSelectedBounds();
        }
        if (baseBounds) {
            VoxelBounds movedBounds{
                { baseBounds->min.x + m_moveDelta.x, baseBounds->min.y + m_moveDelta.y, baseBounds->min.z + m_moveDelta.z },
                { baseBounds->max.x + m_moveDelta.x, baseBounds->max.y + m_moveDelta.y, baseBounds->max.z + m_moveDelta.z }
            };
            VoxelRenderer3D::DrawBoundsBox(movedBounds, voxelSize, GetColor(95, 255, 165), true);
        }
    }
    else {
        auto displayBounds = m_selection.GetBoxBounds();
        if (!displayBounds && (m_toolMode == VoxelToolMode::Move || m_selection.GetSelectedBlockCount() > 1)) {
            displayBounds = m_selection.GetSelectedBounds();
        }
        if (displayBounds) {
            VoxelRenderer3D::DrawBoundsBox(*displayBounds, voxelSize, GetColor(255, 220, 75), false);
        }
    }

    VoxelRenderer3D::End3DPass();
    VoxelEditorUI::RenderHudOverlay(*this);
}

void VoxelEditor3D::RenderUI(
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog) {

    VoxelEditorUI::RenderToolsWindow(
        *this,
        screenWidth,
        screenHeight,
        openFileDialog);
}

} // namespace Core3D
