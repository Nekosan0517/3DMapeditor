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

    // 1. Selected blocks & selection range box
    if (m_selection.HasSelectedBlocks()) {
        VoxelRenderer3D::DrawSelectedBlocks(m_selection.GetSelectedCoords(), voxelSize);
    }

    if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA()) {
        auto cursor = GetCurrentGridCursorCoord(true);
        VoxelCoord endC = cursor ? *cursor : *m_selection.GetBoxAnchorA();
        VoxelBounds liveBox = VoxelBounds::FromCorners(*m_selection.GetBoxAnchorA(), endC);
        VoxelRenderer3D::DrawBoundsBox(liveBox, voxelSize, GetColor(255, 215, 70), true);
    }
    else if (auto boxBounds = m_selection.GetBoxBounds()) {
        VoxelRenderer3D::DrawBoundsBox(*boxBounds, voxelSize, GetColor(255, 190, 50), false);
    }

    // 2. Tool-specific 3D previews
    const auto& defs = m_registry.GetAll();
    const bool selectedHasOrientation =
        (!defs.empty() && m_selectedBlockIndex < defs.size())
            ? defs[m_selectedBlockIndex].hasOrientation
            : false;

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
