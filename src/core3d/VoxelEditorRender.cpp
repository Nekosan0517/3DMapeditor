#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/VoxelEditorUI.h"
#include "core3d/VoxelGridRenderer.h"

namespace Core3D {

namespace {

// Side effect: issues DxLib 3D draw calls and toggles lighting state inside DrawHoverPreview.
void DrawSimpleHoverPreview(const VoxelCoord& coord, float voxelSize, HoverPreviewMode mode) {
    VoxelRenderer3D::DrawHoverPreview(
        coord,
        BlockFacing::North,
        BlockQuarterTurn::Deg0,
        false,
        voxelSize,
        mode);
}

} // namespace

void VoxelEditor3D::RenderScene(int /*screenWidth*/, int /*screenHeight*/) {
    m_camera.ApplyToDxLib();

    VoxelRenderer3D::Begin3DPass();

    const float voxelSize = m_voxelMap.GetVoxelSize();
    m_lastRenderStats = VoxelRenderer3D::DrawVoxelMap(
        m_voxelMap,
        m_registry,
        m_modelCache,
        m_chunkCache,
        m_renderOptions);

    const bool drawFillPlaneGrid =
        m_renderOptions.showGrid &&
        m_toolMode == VoxelToolMode::Fill &&
        m_fillStep == FillSelectionStep::SelectPlaneXZ;
    const bool drawFillVerticalGrid =
        m_renderOptions.showGrid &&
        m_toolMode == VoxelToolMode::Fill &&
        m_fillStep == FillSelectionStep::SelectHeightY;

    if (m_editBounds) {
        const bool drawBoundedPlane = m_renderOptions.showGrid && !drawFillPlaneGrid && !drawFillVerticalGrid;
        VoxelGridRenderer::DrawBoundedGrid(*m_editBounds, m_activeLayerY, voxelSize, drawBoundedPlane);
    }

    if (drawFillPlaneGrid) {
        VoxelGridRenderer::DrawFillOriginGrid(m_fillCornerA, voxelSize, m_renderOptions.gridHalfExtent);
    }
    else if (drawFillVerticalGrid) {
        const int previewY = m_fillHoverHeightY.value_or(m_fillCornerA.y);
        VoxelGridRenderer::DrawFillVerticalGrid(
            m_fillCornerA,
            m_fillCornerB,
            previewY,
            m_fillVerticalUseXY,
            voxelSize,
            m_renderOptions.gridHalfExtent);
    }
    else if (m_renderOptions.showGrid && !m_editBounds) {
        VoxelGridRenderer::DrawGrid(m_activeLayerY, voxelSize, m_renderOptions.gridHalfExtent);
    }

    // 1. Selected blocks highlight
    if (m_selection.HasSelectedBlocks()) {
        VoxelRenderer3D::DrawSelectedBlocks(m_selection.GetSelectedCoordSet(), voxelSize);
    }

    // 2. Tool-specific 3D previews
    const BlockDefinition* selectedDef = m_colorPaintMode ? nullptr : GetSelectedBlockDefinition();
    const bool selectedHasOrientation = selectedDef ? selectedDef->hasOrientation : false;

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

    if (!(m_toolMode == VoxelToolMode::Move && m_isDraggingMove)) {
        m_movePreviewCacheValid = false;
        m_cachedMovePreviewBlocks.clear();
    }

    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        if (auto cursor = GetCurrentGridCursorCoord(false)) {
            auto ghostBlocks = m_clipboard.InstantiateAt(*cursor);
            FilterBlocksToEditBounds(ghostBlocks);
            VoxelRenderer3D::DrawGhostBlocks(ghostBlocks, m_registry, voxelSize, true);
        }
    }
    else if (m_toolMode == VoxelToolMode::Fill) {
        if (auto fillBounds = GetActiveFillBounds()) {
            VoxelRenderer3D::DrawBoundsBox(*fillBounds, voxelSize, GetColor(75, 215, 255), false);
            VoxelBlock tmpl = MakePlacementTemplateBlock({});

            FillPreviewCacheKey key;
            key.bounds = *fillBounds;
            key.shape = m_fillShape;
            key.blockId = tmpl.blockId;
            key.useCustomColor = tmpl.useCustomColor;
            key.customColor = tmpl.customColor;
            key.editBounds = m_editBounds;
            key.valid = true;

            if (!(m_fillPreviewCacheKey == key)) {
                m_fillPreviewCacheKey = key;
                // For large solid boxes, preview only the hollow shell to keep generation and rendering instant.
                const VoxelFillShape previewShape =
                    (m_fillShape == VoxelFillShape::SolidBox && fillBounds->GetVolume() > 2048)
                        ? VoxelFillShape::HollowBox
                        : m_fillShape;
                m_cachedFillPreviewBlocks = BuildFillBlocks(*fillBounds, previewShape, tmpl);
                FilterBlocksToEditBounds(m_cachedFillPreviewBlocks);
            }
            VoxelRenderer3D::DrawGhostBlocks(m_cachedFillPreviewBlocks, m_registry, voxelSize, false);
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
            const uint64_t mapVer = m_voxelMap.GetMutationVersion();
            if (!m_movePreviewCacheValid || m_movePreviewMapVersion != mapVer) {
                m_cachedMovePreviewBlocks = m_selection.CollectSelectedBlocks(m_voxelMap);
                m_movePreviewMapVersion = mapVer;
                m_movePreviewCacheValid = true;
            }
            VoxelRenderer3D::DrawGhostBlocks(
                m_cachedMovePreviewBlocks,
                m_registry,
                voxelSize,
                true,
                m_moveDelta);
        }
        else if (auto cursor = GetCurrentGridCursorCoord(true)) {
            DrawSimpleHoverPreview(*cursor, voxelSize, HoverPreviewMode::Normal);
        }
    }
    else if (m_toolMode == VoxelToolMode::Select || m_toolMode == VoxelToolMode::Rotate) {
        if (m_hoverHit && !m_rotateGizmo.isDragging) {
            DrawSimpleHoverPreview(m_hoverHit->hitCoord, voxelSize, HoverPreviewMode::Select);
        }
    }
    else if (m_toolMode == VoxelToolMode::RangeSelect) {
        if (m_isShiftHeld) {
            if (m_hoverHit) {
                DrawSimpleHoverPreview(m_hoverHit->hitCoord, voxelSize, HoverPreviewMode::Select);
            }
        }
        else if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA() && liveSelectEndCoord) {
            if (*liveSelectEndCoord != *m_selection.GetBoxAnchorA()) {
                DrawSimpleHoverPreview(*m_selection.GetBoxAnchorA(), voxelSize, HoverPreviewMode::Select);
            }
            DrawSimpleHoverPreview(*liveSelectEndCoord, voxelSize, HoverPreviewMode::Normal);
        }
        else if (auto cursor = GetCurrentGridCursorCoord(true)) {
            DrawSimpleHoverPreview(*cursor, voxelSize, HoverPreviewMode::Normal);
        }
    }
    else {
        // Place mode hover preview (suppressed while placement rotation gizmo owns the preview)
        if (!IsPlacementRotateGizmoActive()) {
            if (m_isShiftHeld) {
                if (m_hoverHit) {
                    DrawSimpleHoverPreview(m_hoverHit->hitCoord, voxelSize, HoverPreviewMode::Delete);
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
            VoxelRenderer3D::DrawBoundsBox(baseBounds->Translated(m_moveDelta), voxelSize, GetColor(95, 255, 165), true);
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

    // 4. 3D XYZ 90-degree rotation gizmo and live drag preview (drawn last so rings stay on top)
    RenderRotateGizmoOverlay();

    VoxelRenderer3D::End3DPass();
}

void VoxelEditor3D::RenderUI(
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog) {

    VoxelEditorUI::RenderHudOverlay(*this);
    VoxelEditorUI::RenderToolsWindow(
        *this,
        screenWidth,
        screenHeight,
        openFileDialog);
}

} // namespace Core3D
