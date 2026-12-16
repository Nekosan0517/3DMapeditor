#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/VoxelTransform.h"
#include <string>
#include <vector>

namespace Core3D {

bool VoxelEditor3D::CanRotateCurrentSelection() const {
    const size_t count = m_selection.GetSelectedBlockCount();
    if (count == 0) {
        return false;
    }
    if (count > 1) {
        return true;
    }
    const auto primary = m_selection.GetPrimaryCoord();
    if (!primary) {
        return false;
    }
    const VoxelBlock* block = m_voxelMap.FindBlock(*primary);
    return block != nullptr && IsBlockOrientable(*block);
}

bool VoxelEditor3D::IsPlacementRotateGizmoActive() const {
    return IsSelectedBlockOrientable() &&
           m_toolMode == VoxelToolMode::Place &&
           m_rotateOverlay.active &&
           m_rotateOverlay.isPlacementTarget;
}

bool VoxelEditor3D::IsRotateGizmoVisible() const {
    if (IsPlacementRotateGizmoActive()) {
        return true;
    }
    return CanRotateCurrentSelection() &&
           (m_toolMode == VoxelToolMode::Rotate ||
            (m_rotateOverlay.active && !m_rotateOverlay.isPlacementTarget));
}

void VoxelEditor3D::CloseRotateGizmo() { m_rotateOverlay.Reset(); }

void VoxelEditor3D::CancelRotateGizmoDrag() { m_rotateOverlay.CancelDrag(); }

void VoxelEditor3D::ToggleRotateGizmo() {
    if (m_rotateOverlay.gizmo.isDragging) {
        CancelRotateGizmoDrag();
        m_statusMessage = "回転をキャンセルしました";
        return;
    }
    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        RotateClipboard(!m_input.IsShiftHeld());
        return;
    }
    if (m_toolMode == VoxelToolMode::Rotate) {
        CloseRotateGizmo();
        SetToolMode(VoxelToolMode::Select);
        m_statusMessage = "回転モードを終了しました";
        return;
    }
    if (m_toolMode == VoxelToolMode::Place && !m_colorPaintMode) {
        if (!IsSelectedBlockOrientable()) {
            CloseRotateGizmo();
            m_statusMessage = "配置向きギズモ: 選択中のブロックは向き変更に非対応です";
            return;
        }
        if (IsPlacementRotateGizmoActive()) {
            CloseRotateGizmo();
            m_statusMessage = "配置向きギズモを閉じました";
            return;
        }
        VoxelCoord anchor = ClampCoordToEditBounds({ 0, m_activeLayerY, 0 });
        if (m_hoverPlaceCoord) {
            anchor = *m_hoverPlaceCoord;
        }
        else if (m_hoverHit && IsCoordEditable(m_hoverHit->adjacentCoord)) {
            anchor = m_hoverHit->adjacentCoord;
        }
        ResetMoveDragState();
        m_rotateOverlay.Reset();
        m_rotateOverlay.active = true;
        m_rotateOverlay.isPlacementTarget = true;
        m_rotateOverlay.placementAnchor = anchor;
        m_statusMessage = "配置向きギズモ: 赤(X)/緑(Y)/青(Z)リングを左ドラッグで90°回転 (R/Escで終了)";
        return;
    }

    m_selection.PruneMissingBlocks(m_voxelMap);
    if (!m_selection.HasSelectedBlocks()) {
        m_statusMessage = "回転ギズモ: 先にブロックを選択してください (配置モードでは配置向きを変更可)";
        return;
    }
    if (!CanRotateCurrentSelection()) {
        CloseRotateGizmo();
        m_statusMessage = "回転ギズモ: 選択中のブロックは向き変更に非対応です（複数選択で塊回転可）";
        return;
    }

    if (m_rotateOverlay.active && !m_rotateOverlay.isPlacementTarget) {
        CloseRotateGizmo();
        m_statusMessage = "回転ギズモを閉じました";
    }
    else {
        ResetMoveDragState();
        m_rotateOverlay.Reset();
        m_rotateOverlay.active = true;
        m_rotateOverlay.isPlacementTarget = false;
        m_statusMessage = "回転ギズモ: 赤(X)/緑(Y)/青(Z)リングを左ドラッグで90°回転 (R/Escで終了)";
    }
}

bool VoxelEditor3D::TryGetRotateGizmoTransform(
    VoxelBounds& outBounds, VECTOR& outCenter, float& outRadius) const {
    if (!IsRotateGizmoVisible()) {
        return false;
    }
    const float voxelSize = m_voxelMap.GetVoxelSize();
    if (IsPlacementRotateGizmoActive()) {
        const BlockDefinition* def = GetSelectedBlockDefinition();
        const BlockFootprint fp = def ? def->footprint.Sanitized() : BlockFootprint{};
        outBounds = GetOccupiedBounds(m_rotateOverlay.placementAnchor, fp, m_placementFacing, m_placementTurn);
        const Vec3 c = BoundsToWorldCenter(outBounds, voxelSize);
        outCenter = VGet(c.x, c.y, c.z);
        outRadius = VoxelRotateGizmo::ComputeRadius(
            fp.IsUnit() ? std::nullopt : std::optional<VoxelBounds>(outBounds), voxelSize);
        return true;
    }
    auto bounds = m_selection.GetSelectedOccupiedBounds(m_voxelMap);
    if (!bounds) {
        return false;
    }
    outBounds = *bounds;
    const Vec3 c = BoundsToWorldCenter(*bounds, voxelSize);
    outCenter = VGet(c.x, c.y, c.z);
    outRadius = VoxelRotateGizmo::ComputeRadius(bounds, voxelSize);
    return true;
}

bool VoxelEditor3D::TryHandleRotateGizmoMousePress() {
    VoxelBounds bounds{};
    VECTOR center{};
    float radius = 1.0f;
    if (!TryGetRotateGizmoTransform(bounds, center, radius)) {
        return false;
    }

    const int mx = m_input.GetMouseX();
    const int my = m_input.GetMouseY();
    float hitAngle = 0.0f;
    auto hitAxis = VoxelRotateGizmo::HitTest(center, radius, mx, my, &hitAngle);
    if (!hitAxis) {
        if (IsPlacementRotateGizmoActive()) {
            CloseRotateGizmo();
            m_statusMessage = "配置向きギズモを閉じました";
            return true;
        }
        return false;
    }

    VoxelRotateGizmo::BeginDrag(m_rotateOverlay.gizmo, *hitAxis, center, radius, mx, my, hitAngle);
    m_rotateOverlay.previewBaseBlocks = IsPlacementRotateGizmoActive()
        ? std::vector<VoxelBlock>{}
        : m_selection.CollectSelectedBlocks(m_voxelMap);
    m_statusMessage = std::string(RotateAxisToDisplayName(*hitAxis)) + " 回転ドラッグ中 (0° / Escで取消)";
    return true;
}

void VoxelEditor3D::UpdateRotateGizmoHoverAndDrag() {
    auto& gizmo = m_rotateOverlay.gizmo;
    if (!gizmo.isDragging) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        if (!m_selection.HasSelectedBlocks() && m_rotateOverlay.active && !m_rotateOverlay.isPlacementTarget) {
            CloseRotateGizmo();
        }
    }

    VoxelBounds bounds{};
    VECTOR center{};
    float radius = 1.0f;
    if (!TryGetRotateGizmoTransform(bounds, center, radius)) {
        gizmo.hoveredAxis.reset();
        if (gizmo.isDragging) {
            CancelRotateGizmoDrag();
        }
        return;
    }

    const int mx = m_input.GetMouseX();
    const int my = m_input.GetMouseY();
    if (!gizmo.isDragging) {
        gizmo.hoveredAxis = m_input.CanStartLeftAction()
            ? VoxelRotateGizmo::HitTest(center, radius, mx, my)
            : std::nullopt;
        return;
    }

    if (m_input.IsLeftMouseDown()) {
        if (!m_input.CanContinueLeftDrag()) {
            CancelRotateGizmoDrag();
            m_statusMessage = "回転をキャンセルしました";
            return;
        }
        const int prevSteps = gizmo.snappedQuarterSteps;
        const int nextSteps = VoxelRotateGizmo::UpdateDrag(gizmo, center, radius, mx, my);
        if (nextSteps != prevSteps) {
            const int deg = nextSteps * 90;
            m_statusMessage = std::string(RotateAxisToDisplayName(gizmo.dragAxis)) +
                " 回転: " + (deg > 0 ? "+" : "") + std::to_string(deg) + "° (離して確定 / Escで取消)";
        }
        return;
    }

    const RotateAxis axis = gizmo.dragAxis;
    const int steps = NormalizeQuarterSteps(gizmo.snappedQuarterSteps);
    const bool isPlacement = IsPlacementRotateGizmoActive();
    CancelRotateGizmoDrag();

    if (steps == 0) {
        m_statusMessage = "回転変更なし (0°)";
        return;
    }

    if (isPlacement) {
        RotatePlacementAroundWorldAxis(axis, steps);
        m_statusMessage = std::string("配置向き (") + RotateAxisToDisplayName(axis) + " +" +
            std::to_string(steps * 90) + "°): " + FacingToDisplayName(m_placementFacing) +
            " (" + std::to_string(QuarterTurnToDegrees(m_placementTurn)) + "°)";
        return;
    }

    RotateSelectedBlocksAroundAxis(axis, steps);
}

bool VoxelEditor3D::RotateSelectedBlocksAroundAxis(RotateAxis axis, int quarterSteps) {
    const int steps = NormalizeQuarterSteps(quarterSteps);
    if (steps == 0) {
        return false;
    }

    m_selection.PruneMissingBlocks(m_voxelMap);
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    auto bounds = VoxelBounds::FromBlocks(blocks);
    if (blocks.empty() || !bounds) {
        return false;
    }

    const auto oldCoords = ExtractCoords(blocks);
    for (auto& b : blocks) {
        if (!IsBlockOrientable(b)) {
            b.hasOrientation = false;
            b.facing = BlockFacing::North;
            b.quarterTurn = BlockQuarterTurn::Deg0;
        }
    }
    auto rotatedBlocks = RotateBlocksAroundBoundsCenter(blocks, *bounds, axis, steps);
    bool anyChanged = false;
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (!(blocks[i].coord == rotatedBlocks[i].coord) ||
            blocks[i].facing != rotatedBlocks[i].facing ||
            blocks[i].quarterTurn != rotatedBlocks[i].quarterTurn ||
            blocks[i].hasOrientation != rotatedBlocks[i].hasOrientation) {
            anyChanged = true;
            break;
        }
    }
    if (!anyChanged) {
        m_statusMessage = "回転変更なし";
        return false;
    }

    for (const auto& b : rotatedBlocks) {
        VoxelBounds occBounds;
        if (!TryComputeOccupiedBounds(b.coord, b.footprint, b.facing, b.quarterTurn, occBounds) ||
            !IsBoundsEditable(occBounds)) {
            m_statusMessage = "回転失敗: 編集範囲の外に出るため回転できません";
            return false;
        }
    }

    const BatchValidationResult val = m_voxelMap.ValidateBatchMutation(rotatedBlocks, oldCoords);
    if (!val.valid) {
        m_statusMessage = "回転失敗: 他のブロックと重なるため回転できません";
        return false;
    }

    const std::string label = std::string(RotateAxisToDisplayName(axis)) +
        "回転 +" + std::to_string(steps * 90) + "° (" + std::to_string(rotatedBlocks.size()) + "個)";
    const std::optional<VoxelBounds> nextBox = m_selection.HasBox()
        ? VoxelBounds::FromBlocks(rotatedBlocks)
        : std::nullopt;

    const bool committed = CommitMapMutations(
        label, rotatedBlocks, oldCoords,
        [&](VoxelEditorStateSnapshot& state) { ReplaceSelectionInSnapshot(state, rotatedBlocks, nextBox); });
    if (committed) {
        FocusCameraOnSelection();
        m_statusMessage = label;
        return true;
    }
    return false;
}

} // namespace Core3D
