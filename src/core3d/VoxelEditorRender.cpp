#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/BlockVisualResolver.h"
#include "core3d/ModelRenderer.h"
#include "core3d/VoxelGridRenderer.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTransform.h"

namespace Core3D {

namespace {

void DrawTranslucentModelIfLoaded(
    ModelCache& cache, const std::string& modelPath, const VoxelCoord& coord, BlockFootprint footprint,
    float voxelSize, BlockFacing facing, BlockQuarterTurn turn, int alpha, bool isUserVoxel,
    const ModelPlacementTransform& placement = {}) {
    if (modelPath.empty()) { return; }
    if (const auto model = cache.GetOrLoad(modelPath)) {
        MATRIX worldMat = GetVoxelWorldMatrix(coord, footprint, voxelSize, facing, turn);
        if (isUserVoxel) {
            if (voxelSize != 1.0f) {
                worldMat = MMult(MGetScale(VGet(voxelSize, voxelSize, voxelSize)), worldMat);
            }
        }
        else {
            MATRIX local = ModelPlacement::BuildLocalMatrix(placement);
            if (voxelSize != 1.0f) {
                local = MMult(local, MGetScale(VGet(voxelSize, voxelSize, voxelSize)));
            }
            worldMat = MMult(local, worldMat);
        }
        ModelRenderer::DrawTranslucent(*model, worldMat, alpha);
    }
}

void DrawHoverTargetBlock(
    const VoxelMap& map, const VoxelCoord& hitCoord, float voxelSize, HoverPreviewMode mode) {
    if (const VoxelBlock* blk = map.FindOccupyingBlock(hitCoord)) {
        VoxelRenderer3D::DrawHoverPreview(
            blk->coord, blk->facing, blk->quarterTurn, false, voxelSize, mode, blk->footprint);
    }
    else {
        VoxelRenderer3D::DrawSimpleHoverPreview(hitCoord, voxelSize, mode);
    }
}

} // namespace

void VoxelEditor3D::RenderEditGrids(float voxelSize) const {
    const bool inFill = m_gridOptions.showGrid && m_toolMode == VoxelToolMode::Fill;
    const bool drawFillPlaneGrid = inFill && m_fillTool.state.step == FillSelectionStep::SelectPlaneXZ;
    const bool drawFillVerticalGrid = inFill && m_fillTool.state.step == FillSelectionStep::SelectHeightY;

    if (m_editBounds) {
        const bool drawBoundedPlane = m_gridOptions.showGrid && !drawFillPlaneGrid && !drawFillVerticalGrid;
        VoxelGridRenderer::DrawBoundedGrid(
            *m_editBounds, m_activeLayerY, voxelSize, drawBoundedPlane, m_gridOptions.blockSubdivisionStep);
    }
    if (drawFillPlaneGrid) {
        VoxelGridRenderer::DrawFillOriginGrid(m_fillTool.state.cornerA, voxelSize, m_gridOptions.gridHalfExtent);
    }
    else if (drawFillVerticalGrid) {
        const int previewY = m_fillTool.hoverHeightY.value_or(m_fillTool.state.cornerA.y);
        VoxelGridRenderer::DrawFillVerticalGrid(
            m_fillTool.state.cornerA, m_fillTool.state.cornerB, previewY,
            m_fillTool.state.verticalUseXY, voxelSize, m_gridOptions.gridHalfExtent);
    }
    else if (m_gridOptions.showGrid && !m_editBounds) {
        VoxelGridRenderer::DrawGrid(m_activeLayerY, voxelSize, m_gridOptions.gridHalfExtent);
    }
}

void VoxelEditor3D::RenderToolPreview(float voxelSize, const std::optional<VoxelCoord>& liveSelectEndCoord) {
    const BlockDefinition* selectedDef = m_colorPaintMode ? nullptr : GetSelectedBlockDefinition();
    const BlockFootprint selectedFp = selectedDef ? selectedDef->footprint.Sanitized() : BlockFootprint{};
    const bool selectedHasOrientation = selectedDef ? (selectedDef->hasOrientation || !selectedFp.IsUnit()) : false;
    if (!(m_toolMode == VoxelToolMode::Move && m_moveTool.isDragging)) { m_previewCache.InvalidateMove(); }
    if (m_toolMode != VoxelToolMode::Paste) { m_previewCache.InvalidatePaste(); }

    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        if (auto cursor = GetCurrentGridCursorCoord(false)) {
            if (!m_editBounds.has_value()) {
                VoxelRenderer3D::DrawGhostBlocks(m_clipboard.GetBlocks(), m_registry, voxelSize, true, *cursor);
            }
            else {
                const EditorPreviewCache::PasteKey key{ *cursor, m_clipboard.GetVersion(), m_editBounds, true };
                if (!(m_previewCache.pasteKey == key)) {
                    m_previewCache.pasteKey = key;
                    m_previewCache.pasteBlocks = m_clipboard.InstantiateAt(*cursor);
                    FilterBlocksToEditBounds(m_previewCache.pasteBlocks);
                }
                VoxelRenderer3D::DrawGhostBlocks(m_previewCache.pasteBlocks, m_registry, voxelSize, true);
            }
        }
        return;
    }

    if (m_toolMode == VoxelToolMode::Fill) {
        if (auto fillBounds = GetActiveFillBounds()) {
            VoxelRenderer3D::DrawBoundsBox(*fillBounds, voxelSize, GetColor(75, 215, 255), false);
            const VoxelBlock tmpl = MakePlacementTemplateBlock({});
            const EditorPreviewCache::FillKey key{
                *fillBounds, m_fillTool.state.shape, tmpl.blockId, tmpl.footprint, tmpl.facing, tmpl.quarterTurn,
                tmpl.useCustomColor, tmpl.customColor, m_editBounds, true };
            if (!(m_previewCache.fillKey == key)) {
                m_previewCache.fillKey = key;
                const VoxelFillShape previewShape =
                    (m_fillTool.state.shape == VoxelFillShape::SolidBox && fillBounds->GetVolume() > 2048)
                        ? VoxelFillShape::HollowBox : m_fillTool.state.shape;
                m_previewCache.fillBlocks = BuildFillBlocks(*fillBounds, previewShape, tmpl);
                FilterBlocksToEditBounds(m_previewCache.fillBlocks);
            }
            VoxelRenderer3D::DrawGhostBlocks(m_previewCache.fillBlocks, m_registry, voxelSize, false);
        }
        else if (m_hoverPlaceCoord) {
            VoxelRenderer3D::DrawHoverPreview(
                *m_hoverPlaceCoord, m_placementFacing, m_placementTurn, selectedHasOrientation, voxelSize,
                HoverPreviewMode::Normal, selectedFp);
        }
        return;
    }

    if (m_toolMode == VoxelToolMode::Move) {
        if (m_moveTool.isDragging) {
            const uint64_t mapVer = m_voxelMap.GetMutationVersion();
            if (!m_previewCache.moveValid || m_previewCache.moveMapVersion != mapVer) {
                m_previewCache.moveBlocks = m_selection.CollectSelectedBlocks(m_voxelMap);
                m_previewCache.moveMapVersion = mapVer;
                m_previewCache.moveValid = true;
            }
            VoxelRenderer3D::DrawGhostBlocks(m_previewCache.moveBlocks, m_registry, voxelSize, true, m_moveTool.delta);
        }
        else if (auto cursor = GetCurrentGridCursorCoord(true)) {
            VoxelRenderer3D::DrawSimpleHoverPreview(*cursor, voxelSize, HoverPreviewMode::Normal);
        }
        return;
    }

    if (m_toolMode == VoxelToolMode::Select || m_toolMode == VoxelToolMode::Rotate) {
        if (m_hoverHit && !m_rotateOverlay.gizmo.isDragging) {
            DrawHoverTargetBlock(m_voxelMap, m_hoverHit->hitCoord, voxelSize, HoverPreviewMode::Select);
        }
        return;
    }
    if (m_toolMode == VoxelToolMode::RangeSelect) {
        if (m_input.IsShiftHeld()) {
            if (m_hoverHit) { DrawHoverTargetBlock(m_voxelMap, m_hoverHit->hitCoord, voxelSize, HoverPreviewMode::Select); }
        }
        else if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA() && liveSelectEndCoord) {
            if (*liveSelectEndCoord != *m_selection.GetBoxAnchorA()) {
                VoxelRenderer3D::DrawSimpleHoverPreview(*m_selection.GetBoxAnchorA(), voxelSize, HoverPreviewMode::Select);
            }
            VoxelRenderer3D::DrawSimpleHoverPreview(*liveSelectEndCoord, voxelSize, HoverPreviewMode::Normal);
        }
        else if (auto cursor = GetCurrentGridCursorCoord(true)) {
            VoxelRenderer3D::DrawSimpleHoverPreview(*cursor, voxelSize, HoverPreviewMode::Normal);
        }
        return;
    }
    if (!IsPlacementRotateGizmoActive()) {
        if (m_input.IsShiftHeld()) {
            if (m_hoverHit) { DrawHoverTargetBlock(m_voxelMap, m_hoverHit->hitCoord, voxelSize, HoverPreviewMode::Delete); }
        }
        else if (m_hoverPlaceCoord) {
            const VoxelBlock previewBlock = MakePlacementTemplateBlock(*m_hoverPlaceCoord);
            const bool canPlace = m_voxelMap.CanPlaceBlock(previewBlock);
            if (!selectedFp.IsUnit() && canPlace && selectedDef && !selectedDef->defaultModelPath.empty()) {
                DrawTranslucentModelIfLoaded(m_modelCache, selectedDef->defaultModelPath, *m_hoverPlaceCoord, selectedFp,
                    voxelSize, m_placementFacing, m_placementTurn, 145, selectedDef->sourceKind == BlockSourceKind::UserVoxel,
                    selectedDef->modelTransform);
            }
            VoxelRenderer3D::DrawHoverPreview(
                *m_hoverPlaceCoord, m_placementFacing, m_placementTurn, selectedHasOrientation, voxelSize,
                canPlace ? HoverPreviewMode::Normal : HoverPreviewMode::Delete, selectedFp);
        }
    }
}

void VoxelEditor3D::RenderSelectionBounds(float voxelSize, const std::optional<VoxelCoord>& liveSelectEndCoord) const {
    if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA() && liveSelectEndCoord) {
        VoxelRenderer3D::DrawBoundsBox(VoxelBounds::FromCorners(*m_selection.GetBoxAnchorA(), *liveSelectEndCoord), voxelSize, GetColor(255, 215, 70), true);
    }
    else if (m_toolMode == VoxelToolMode::Move && m_moveTool.isDragging) {
        auto baseBounds = m_selection.GetBoxBounds();
        if (!baseBounds) { baseBounds = m_selection.GetSelectedOccupiedBounds(m_voxelMap); }
        if (baseBounds) {
            VoxelRenderer3D::DrawBoundsBox(baseBounds->Translated(m_moveTool.delta), voxelSize, GetColor(95, 255, 165), true);
        }
    }
    else {
        auto displayBounds = m_selection.GetBoxBounds();
        if (!displayBounds && (m_toolMode == VoxelToolMode::Move || m_selection.GetSelectedBlockCount() > 1)) {
            displayBounds = m_selection.GetSelectedOccupiedBounds(m_voxelMap);
        }
        if (displayBounds) { VoxelRenderer3D::DrawBoundsBox(*displayBounds, voxelSize, GetColor(255, 220, 75), false); }
    }
}

void VoxelEditor3D::RenderRotateGizmoOverlay() {
    VoxelBounds bounds{};
    VECTOR center{};
    float radius = 1.0f;
    if (!TryGetRotateGizmoTransform(bounds, center, radius)) { m_previewCache.InvalidateRotate(); return; }

    const float voxelSize = m_voxelMap.GetVoxelSize();
    const auto& gizmo = m_rotateOverlay.gizmo;
    if (!gizmo.isDragging) { m_previewCache.InvalidateRotate(); }

    if (IsPlacementRotateGizmoActive()) {
        const VoxelCoord anchor = m_rotateOverlay.placementAnchor;
        BlockFacing previewFacing = m_placementFacing;
        BlockQuarterTurn previewTurn = m_placementTurn;
        if (gizmo.isDragging && gizmo.snappedQuarterSteps != 0) {
            RotateBlockAroundWorldAxis(previewFacing, previewTurn, gizmo.dragAxis, gizmo.snappedQuarterSteps);
        }
        const BlockDefinition* def = GetSelectedBlockDefinition();
        const BlockFootprint fp = def ? def->footprint.Sanitized() : BlockFootprint{};
        if (def) {
            if (!def->defaultModelPath.empty()) {
                DrawTranslucentModelIfLoaded(m_modelCache, def->defaultModelPath, anchor, fp, voxelSize,
                    previewFacing, previewTurn, 185, def->sourceKind == BlockSourceKind::UserVoxel,
                    def->modelTransform);
            }
            else {
                VoxelBlock ghost = MakePlacementTemplateBlock(anchor);
                ghost.facing = previewFacing;
                ghost.quarterTurn = previewTurn;
                ghost.hasOrientation = IsSelectedBlockOrientable();
                VoxelRenderer3D::DrawGhostBlocks({ ghost }, m_registry, voxelSize, false);
            }
        }
        VoxelRenderer3D::DrawHoverPreview(anchor, previewFacing, previewTurn, true, voxelSize, HoverPreviewMode::Normal, fp);
    }
    else if (gizmo.isDragging && !m_rotateOverlay.previewBaseBlocks.empty()) {
        const int steps = NormalizeQuarterSteps(gizmo.snappedQuarterSteps);
        if (steps != 0) {
            const EditorPreviewCache::RotateKey key{
                gizmo.dragAxis, steps, m_rotateOverlay.previewBaseBlocks.size(),
                m_rotateOverlay.previewBaseBlocks.front().coord, bounds, true };
            if (!(m_previewCache.rotateKey == key)) {
                m_previewCache.rotateKey = key;
                std::vector<VoxelBlock> sanitizedBase = m_rotateOverlay.previewBaseBlocks;
                for (auto& b : sanitizedBase) {
                    if (!IsBlockOrientable(b)) {
                        b.hasOrientation = false;
                        b.facing = BlockFacing::North;
                        b.quarterTurn = BlockQuarterTurn::Deg0;
                    }
                }
                m_previewCache.rotatedBlocks = RotateBlocksAroundBoundsCenter(
                    sanitizedBase, bounds, gizmo.dragAxis, steps);
                m_previewCache.rotatedBounds = VoxelBounds::FromBlocks(m_previewCache.rotatedBlocks);
            }
            VoxelRenderer3D::DrawGhostBlocks(m_previewCache.rotatedBlocks, m_registry, voxelSize, true);
            if (m_previewCache.rotatedBlocks.size() == 1) {
                const VoxelBlock& b = m_previewCache.rotatedBlocks.front();
                const BlockDefinition* def = m_registry.Find(b.blockId);
                DrawTranslucentModelIfLoaded(m_modelCache, ResolveBlockModelPath(b, m_registry), b.coord, b.footprint, voxelSize,
                    b.facing, b.quarterTurn, 175, def && def->sourceKind == BlockSourceKind::UserVoxel,
                    def ? def->modelTransform : ModelPlacementTransform{});
            }
            if (m_previewCache.rotatedBounds) {
                VoxelRenderer3D::DrawBoundsBox(*m_previewCache.rotatedBounds, voxelSize, GetColor(95, 255, 165), false);
            }
        }
    }
    VoxelRotateGizmo::Draw(center, radius, m_camera.GetPosition(), gizmo);
}

void VoxelEditor3D::RenderScene() {
    m_camera.ApplyToDxLib();
    VoxelRenderer3D::Begin3DPass(m_mapRenderOptions.ambientBrightness);

    const float voxelSize = m_voxelMap.GetVoxelSize();
    m_lastRenderStats = VoxelRenderer3D::DrawVoxelMap(m_voxelMap, m_registry, m_modelCache, m_chunkCache, m_mapRenderOptions);
    RenderEditGrids(voxelSize);
    if (m_selection.HasSelectedBlocks()) {
        VoxelRenderer3D::DrawSelectedBlocks(m_selection.GetSelectedCoordSet(), m_voxelMap, voxelSize);
    }

    std::optional<VoxelCoord> liveSelectEndCoord;
    if (m_isSelectingBoxSecondCorner && m_selection.GetBoxAnchorA()) {
        if (auto cursor = GetCurrentGridCursorCoord(true)) { liveSelectEndCoord = *cursor; }
        else if (m_selectHoverEndCoord) { liveSelectEndCoord = *m_selectHoverEndCoord; }
        else { liveSelectEndCoord = *m_selection.GetBoxAnchorA(); }
    }
    RenderToolPreview(voxelSize, liveSelectEndCoord);
    RenderSelectionBounds(voxelSize, liveSelectEndCoord);
    RenderRotateGizmoOverlay();
    VoxelRenderer3D::End3DPass();
}

} // namespace Core3D
