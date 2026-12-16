#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/VoxelFootprint.h"
#include <tuple>

namespace Core3D {

const char* ToolModeToDisplayName(VoxelToolMode mode) {
    switch (mode) {
        case VoxelToolMode::Place:       return "配置";
        case VoxelToolMode::Select:      return "選択";
        case VoxelToolMode::RangeSelect: return "範囲選択";
        case VoxelToolMode::Fill:        return "一括配置";
        case VoxelToolMode::Move:        return "移動";
        case VoxelToolMode::Rotate:      return "回転";
        case VoxelToolMode::Paste:       return "貼付";
    }
    return "配置";
}

const char* FillStepToDisplayName(FillSelectionStep step) {
    switch (step) {
        case FillSelectionStep::Idle:          return "1/3: 起点をクリック";
        case FillSelectionStep::SelectPlaneXZ: return "2/3: XZ範囲をクリック";
        case FillSelectionStep::SelectHeightY: return "3/3: 高さYをクリック";
        case FillSelectionStep::Ready:         return "準備完了 (Enterで実行)";
    }
    return "1/3: 起点をクリック";
}

VoxelEditor3D::VoxelEditor3D(BlockRegistry& registry, ModelCache& modelCache)
    : m_registry(registry), m_modelCache(modelCache) {
    m_camera.Reset();
}

void VoxelEditor3D::Update(bool allowMouseInput, bool allowKeyboardInput) {
    m_input.Poll(allowMouseInput, allowKeyboardInput);

    // On right mouse press, smoothly re-center on the selected block(s) if panned away.
    if (m_input.IsRightMouseJustPressed()) {
        FocusCameraOnSelection();
    }

    m_camera.Update(
        m_input,
        m_input.CanUseRightMouse(),
        m_input.CanUseMiddleMouse(),
        m_input.IsMouseAllowed());
    m_camera.ApplyToDxLib();

    if (m_input.IsMouseAllowed()) {
        UpdateHoverTarget();
    }
    else {
        m_hoverHit.reset();
        m_hoverPlaceCoord.reset();
        m_fillTool.ClearHover();
    }

    auto captureHoverSignature = [this]() {
        const Vec3 pos = m_camera.GetPosition();
        const Vec3 tgt = m_camera.GetTarget();
        return std::tuple{
            m_voxelMap.GetMutationVersion(),
            m_activeLayerY,
            m_toolMode,
            m_fillTool.state.step,
            m_fillTool.state.cornerA,
            m_fillTool.state.cornerB,
            pos.x, pos.y, pos.z,
            tgt.x, tgt.y, tgt.z
        };
    };

    auto prevHoverSig = captureHoverSignature();
    if (m_input.IsKeyboardAllowed()) {
        HandleKeyboardShortcuts();
    }
    if (m_input.IsMouseAllowed()) {
        const auto nextSig = captureHoverSignature();
        if (nextSig != prevHoverSig) {
            m_camera.ApplyToDxLib();
            UpdateHoverTarget();
            prevHoverSig = nextSig;
        }
    }

    if (m_input.CanStartLeftAction()) {
        HandleMouseActions();
    }

    UpdateMoveToolDrag();
    UpdateRotateGizmoHoverAndDrag();

    if (m_input.IsMouseAllowed() && captureHoverSignature() != prevHoverSig) {
        m_camera.ApplyToDxLib();
        UpdateHoverTarget();
    }
}

void VoxelEditor3D::UpdateHoverTarget() {
    const Ray3D ray = m_camera.ScreenToRay(m_input.GetMouseX(), m_input.GetMouseY());
    m_hoverHit = RaycastVoxelMap(ray, m_voxelMap, m_activeLayerY);

    const BlockDefinition* selectedDef = m_colorPaintMode ? nullptr : GetSelectedBlockDefinition();
    const BlockFootprint selectedFp = selectedDef ? selectedDef->footprint.Sanitized() : BlockFootprint{};

    if (m_hoverHit) {
        if (m_hoverHit->adjacentCoord.y >= m_activeLayerY) {
            const VoxelCoord candidate = selectedFp.IsUnit()
                ? m_hoverHit->adjacentCoord
                : ComputeAdjacentPlacementAnchor(
                    m_hoverHit->adjacentCoord, m_hoverHit->hitNormal,
                    selectedFp, m_placementFacing, m_placementTurn);
            const VoxelBounds candBounds = GetOccupiedBounds(candidate, selectedFp, m_placementFacing, m_placementTurn);
            if (candBounds.min.y >= m_activeLayerY && IsBoundsEditable(candBounds)) {
                m_hoverPlaceCoord = candidate;
            }
            else {
                m_hoverPlaceCoord = std::nullopt;
            }
        }
        else {
            m_hoverPlaceCoord = std::nullopt;
        }
    }
    else {
        auto planeHit = RaycastEditPlane(
            ray,
            m_activeLayerY,
            m_voxelMap.GetVoxelSize(),
            m_gridOptions.gridHalfExtent);
        if (planeHit) {
            const VoxelBounds candBounds = GetOccupiedBounds(*planeHit, selectedFp, m_placementFacing, m_placementTurn);
            m_hoverPlaceCoord = IsBoundsEditable(candBounds) ? std::optional<VoxelCoord>(*planeHit) : std::nullopt;
        }
        else {
            m_hoverPlaceCoord = std::nullopt;
        }
    }

    if (m_toolMode == VoxelToolMode::Fill && m_fillTool.state.step == FillSelectionStep::SelectPlaneXZ) {
        m_fillTool.hoverPlaneCoord = RaycastHorizontalPlaneAtOrigin(
            ray,
            m_fillTool.state.cornerA,
            m_voxelMap.GetVoxelSize(),
            m_gridOptions.gridHalfExtent);
        if (m_fillTool.hoverPlaneCoord) {
            m_fillTool.hoverPlaneCoord = ClampCoordToEditBounds(*m_fillTool.hoverPlaneCoord);
        }
        m_fillTool.hoverHeightY.reset();
    }
    else if (m_toolMode == VoxelToolMode::Fill && m_fillTool.state.step == FillSelectionStep::SelectHeightY) {
        m_fillTool.hoverPlaneCoord.reset();
        m_fillTool.hoverHeightY = RaycastVerticalHeight(
            ray,
            m_fillTool.state.cornerA,
            m_fillTool.state.cornerB,
            m_fillTool.state.verticalUseXY,
            m_voxelMap.GetVoxelSize(),
            m_gridOptions.gridHalfExtent);
        if (m_fillTool.hoverHeightY) {
            m_fillTool.hoverHeightY = ClampLayerY(*m_fillTool.hoverHeightY);
        }
    }
    else {
        m_fillTool.ClearHover();
    }

    if (m_isSelectingBoxSecondCorner) {
        if (auto selectCursor = GetCurrentGridCursorCoord(true)) {
            m_selectHoverEndCoord = *selectCursor;
        }
    }
    else {
        m_selectHoverEndCoord.reset();
    }
}

std::optional<VoxelCoord> VoxelEditor3D::GetCurrentGridCursorCoord(bool preferExistingBlock) const {
    if (preferExistingBlock && m_hoverHit) {
        return m_hoverHit->hitCoord;
    }
    if (m_hoverPlaceCoord) {
        return m_hoverPlaceCoord;
    }
    if (m_hoverHit) {
        return m_hoverHit->hitCoord;
    }
    return std::nullopt;
}

} // namespace Core3D
