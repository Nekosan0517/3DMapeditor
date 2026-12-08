#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/ModelLoader.h"
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace Core3D {

namespace {

VoxelBounds ComputeBlocksBounds(const std::vector<VoxelBlock>& blocks) {
    VoxelCoord minC = blocks.front().coord;
    VoxelCoord maxC = minC;
    for (const auto& b : blocks) {
        minC.x = (std::min)(minC.x, b.coord.x);
        minC.y = (std::min)(minC.y, b.coord.y);
        minC.z = (std::min)(minC.z, b.coord.z);
        maxC.x = (std::max)(maxC.x, b.coord.x);
        maxC.y = (std::max)(maxC.y, b.coord.y);
        maxC.z = (std::max)(maxC.z, b.coord.z);
    }
    return VoxelBounds{ minC, maxC };
}

void DrawTranslucentModel(
    ModelCache& modelCache, const std::string& modelPath, const VoxelCoord& coord,
    float voxelSize, BlockFacing facing, BlockQuarterTurn turn, int alpha) {
    if (modelPath.empty()) {
        return;
    }
    if (const auto model = modelCache.GetOrLoad(modelPath)) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
        ModelLoader::DrawTransformed(*model, GetVoxelWorldMatrix(coord, voxelSize, facing, turn));
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

} // namespace

bool VoxelEditor3D::IsPlacementRotateGizmoActive() const {
    return !m_colorPaintMode &&
           m_toolMode == VoxelToolMode::Place &&
           m_rotateGizmo.overlayActive &&
           m_rotateGizmo.isPlacementTarget;
}

bool VoxelEditor3D::IsRotateGizmoVisible() const {
    if (IsPlacementRotateGizmoActive()) {
        return true;
    }
    return m_selection.HasSelectedBlocks() &&
           (m_toolMode == VoxelToolMode::Rotate ||
            (m_rotateGizmo.overlayActive && !m_rotateGizmo.isPlacementTarget));
}

void VoxelEditor3D::CloseRotateGizmo() {
    m_rotateGizmo.Close();
    m_rotatePreviewBaseBlocks.clear();
}

void VoxelEditor3D::ToggleRotateGizmo() {
    if (m_rotateGizmo.isDragging) {
        m_rotateGizmo.CancelDrag();
        m_rotatePreviewBaseBlocks.clear();
        m_statusMessage = "回転をキャンセルしました";
        return;
    }
    if (m_toolMode == VoxelToolMode::Paste && !m_clipboard.IsEmpty()) {
        RotateClipboard(!m_isShiftHeld);
        return;
    }
    if (m_toolMode == VoxelToolMode::Rotate) {
        CloseRotateGizmo();
        SetToolMode(VoxelToolMode::Select);
        m_statusMessage = "回転モードを終了しました";
        return;
    }
    if (m_toolMode == VoxelToolMode::Place && !m_colorPaintMode) {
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
        m_rotateGizmo.Close();
        m_rotateGizmo.overlayActive = true;
        m_rotateGizmo.isPlacementTarget = true;
        m_rotateGizmo.placementAnchor = anchor;
        m_statusMessage = "配置向きギズモ: 赤(X)/緑(Y)/青(Z)リングを左ドラッグで90°回転 (R/Escで終了)";
        return;
    }

    m_selection.PruneMissingBlocks(m_voxelMap);
    if (!m_selection.HasSelectedBlocks()) {
        m_statusMessage = "回転ギズモ: 先にブロックを選択してください (配置モードでは配置向きを変更可)";
        return;
    }

    if (m_rotateGizmo.overlayActive && !m_rotateGizmo.isPlacementTarget) {
        CloseRotateGizmo();
        m_statusMessage = "回転ギズモを閉じました";
    }
    else {
        m_rotateGizmo.Close();
        m_rotateGizmo.overlayActive = true;
        m_rotateGizmo.isPlacementTarget = false;
        m_statusMessage = "回転ギズモ: 赤(X)/緑(Y)/青(Z)リングを左ドラッグで90°回転 (R/Escで終了)";
    }
}

bool VoxelEditor3D::TryGetRotateGizmoTransform(
    VoxelCoord& outPivotCoord, VECTOR& outCenter, float& outRadius) const {
    if (!IsRotateGizmoVisible()) {
        return false;
    }
    const float voxelSize = m_voxelMap.GetVoxelSize();
    if (IsPlacementRotateGizmoActive()) {
        outPivotCoord = m_rotateGizmo.placementAnchor;
        outCenter = VoxelToWorldCenter(outPivotCoord, voxelSize);
        outRadius = VoxelRotateGizmo::ComputeRadius(std::nullopt, voxelSize);
        return true;
    }
    auto bounds = m_selection.GetSelectedBounds();
    if (!bounds) {
        return false;
    }
    outPivotCoord = ComputeSelectionRotationPivot(*bounds);
    outCenter = VoxelToWorldCenter(outPivotCoord, voxelSize);
    outRadius = VoxelRotateGizmo::ComputeRadius(bounds, voxelSize);
    return true;
}

bool VoxelEditor3D::TryHandleRotateGizmoMousePress() {
    VoxelCoord pivot{};
    VECTOR center{};
    float radius = 1.0f;
    if (!TryGetRotateGizmoTransform(pivot, center, radius)) {
        return false;
    }

    int mx = 0, my = 0;
    GetMousePoint(&mx, &my);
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

    const Ray3D ray = m_camera.ScreenToRay(mx, my);
    VoxelRotateGizmo::BeginDrag(m_rotateGizmo, *hitAxis, center, radius, ray, mx, my, hitAngle);
    m_rotatePreviewBaseBlocks = IsPlacementRotateGizmoActive()
        ? std::vector<VoxelBlock>{}
        : m_selection.CollectSelectedBlocks(m_voxelMap);
    m_statusMessage = std::string(RotateAxisToDisplayName(*hitAxis)) + " 回転ドラッグ中 (0° / Escで取消)";
    return true;
}

void VoxelEditor3D::HandleRotateToolClick() {
    if (m_hoverHit) {
        if (m_isShiftHeld) {
            ToggleBlockSelectionAt(m_hoverHit->hitCoord);
        }
        else {
            SelectBlockAt(m_hoverHit->hitCoord);
            m_statusMessage = FormatCoord(m_hoverHit->hitCoord) + " を選択 (リングをドラッグで90°回転)";
        }
    }
    else if (!m_isShiftHeld && !m_selection.IsEmpty()) {
        ClearSelection();
        m_statusMessage = "選択を解除しました";
    }
}

void VoxelEditor3D::UpdateRotateGizmoHoverAndDrag(bool allowMouseInput, bool canUseLeftMouse, bool leftDown) {
    if (!m_rotateGizmo.isDragging) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        if (!m_selection.HasSelectedBlocks() && m_rotateGizmo.overlayActive && !m_rotateGizmo.isPlacementTarget) {
            CloseRotateGizmo();
        }
    }

    VoxelCoord pivot{};
    VECTOR center{};
    float radius = 1.0f;
    if (!TryGetRotateGizmoTransform(pivot, center, radius)) {
        m_rotateGizmo.hoveredAxis.reset();
        if (m_rotateGizmo.isDragging) {
            m_rotateGizmo.CancelDrag();
            m_rotatePreviewBaseBlocks.clear();
        }
        return;
    }

    int mx = 0, my = 0;
    GetMousePoint(&mx, &my);

    if (!m_rotateGizmo.isDragging) {
        m_rotateGizmo.hoveredAxis = allowMouseInput
            ? VoxelRotateGizmo::HitTest(center, radius, mx, my)
            : std::nullopt;
        return;
    }

    if (!canUseLeftMouse) {
        if (!leftDown) {
            m_rotateGizmo.CancelDrag();
            m_rotatePreviewBaseBlocks.clear();
            m_statusMessage = "回転をキャンセルしました";
        }
        return;
    }

    if (leftDown) {
        const int prevSteps = m_rotateGizmo.snappedQuarterSteps;
        const int nextSteps = VoxelRotateGizmo::UpdateDrag(
            m_rotateGizmo, center, radius, m_camera.ScreenToRay(mx, my), mx, my);
        if (nextSteps != prevSteps) {
            const int deg = nextSteps * 90;
            m_statusMessage = std::string(RotateAxisToDisplayName(m_rotateGizmo.dragAxis)) +
                " 回転: " + (deg > 0 ? "+" : "") + std::to_string(deg) + "° (離して確定 / Escで取消)";
        }
        return;
    }

    const RotateAxis axis = m_rotateGizmo.dragAxis;
    const int steps = NormalizeQuarterSteps(m_rotateGizmo.snappedQuarterSteps);
    const bool isPlacement = IsPlacementRotateGizmoActive();
    m_rotateGizmo.CancelDrag();
    m_rotatePreviewBaseBlocks.clear();

    if (steps == 0) {
        m_statusMessage = "回転変更なし (0°)";
        return;
    }

    if (isPlacement) {
        RotateBlockAroundWorldAxis(m_placementFacing, m_placementTurn, axis, steps);
        if (IsHorizontalFacing(m_placementFacing)) {
            m_lastHorizontalPlacementFacing = m_placementFacing;
        }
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
    auto bounds = m_selection.GetSelectedBounds();
    if (blocks.empty() || !bounds) {
        return false;
    }

    const VoxelCoord pivot = ComputeSelectionRotationPivot(*bounds);
    const auto oldCoords = ExtractCoords(blocks);
    auto rotatedBlocks = RotateBlocksAroundPivot(blocks, pivot, axis, steps, !m_colorPaintMode);

    for (const auto& b : rotatedBlocks) {
        if (!IsCoordEditable(b.coord)) {
            m_statusMessage = "回転失敗: 編集範囲の外に出るため回転できません";
            return false;
        }
    }

    const std::string label = std::string(RotateAxisToDisplayName(axis)) +
        "回転 +" + std::to_string(steps * 90) + "° (" + std::to_string(rotatedBlocks.size()) + "個)";
    auto cmd = VoxelBatchCommand::CreateFromMutations(label, m_voxelMap, rotatedBlocks, oldCoords);
    if (!cmd) {
        return false;
    }

    const bool hadBox = m_selection.HasBox();
    const VoxelBounds rotatedBounds = ComputeBlocksBounds(rotatedBlocks);
    const bool committed = CommitStateChange(label, std::move(cmd), [&](VoxelEditorStateSnapshot& state) {
        VoxelSelection nextSel;
        for (const auto& b : rotatedBlocks) {
            nextSel.AddBlock(b.coord);
        }
        if (hadBox) {
            nextSel.SetBox(rotatedBounds.min, rotatedBounds.max);
        }
        state.selection = nextSel.CaptureSnapshot();
        state.isSelectingBoxSecondCorner = false;
    });

    if (committed) {
        FocusCameraOnSelection();
        m_statusMessage = label;
        return true;
    }
    return false;
}

void VoxelEditor3D::RenderRotateGizmoOverlay() const {
    VoxelCoord pivot{};
    VECTOR center{};
    float radius = 1.0f;
    if (!TryGetRotateGizmoTransform(pivot, center, radius)) {
        return;
    }

    const float voxelSize = m_voxelMap.GetVoxelSize();

    if (IsPlacementRotateGizmoActive()) {
        BlockFacing previewFacing = m_placementFacing;
        BlockQuarterTurn previewTurn = m_placementTurn;
        if (m_rotateGizmo.isDragging && m_rotateGizmo.snappedQuarterSteps != 0) {
            RotateBlockAroundWorldAxis(previewFacing, previewTurn, m_rotateGizmo.dragAxis, m_rotateGizmo.snappedQuarterSteps);
        }

        if (const BlockDefinition* def = GetSelectedBlockDefinition()) {
            if (!def->defaultModelPath.empty()) {
                DrawTranslucentModel(
                    m_modelCache, def->defaultModelPath, pivot, voxelSize, previewFacing, previewTurn, 185);
            }
            else {
                VoxelBlock ghost = MakePlacementTemplateBlock(pivot);
                ghost.facing = previewFacing;
                ghost.quarterTurn = previewTurn;
                ghost.hasOrientation = true;
                VoxelRenderer3D::DrawGhostBlocks({ ghost }, m_registry, voxelSize, false);
            }
        }
        VoxelRenderer3D::DrawHoverPreview(pivot, previewFacing, previewTurn, true, voxelSize, HoverPreviewMode::Normal);
    }
    else if (m_rotateGizmo.isDragging && !m_rotatePreviewBaseBlocks.empty()) {
        const int steps = NormalizeQuarterSteps(m_rotateGizmo.snappedQuarterSteps);
        if (steps != 0) {
            auto rotated = RotateBlocksAroundPivot(
                m_rotatePreviewBaseBlocks, pivot, m_rotateGizmo.dragAxis, steps, !m_colorPaintMode);
            VoxelRenderer3D::DrawGhostBlocks(rotated, m_registry, voxelSize, true);

            if (rotated.size() == 1) {
                const VoxelBlock& b = rotated.front();
                std::string modelPath = b.modelPath;
                if (modelPath.empty()) {
                    if (const BlockDefinition* def = m_registry.Find(b.blockId)) {
                        modelPath = def->defaultModelPath;
                    }
                }
                DrawTranslucentModel(m_modelCache, modelPath, b.coord, voxelSize, b.facing, b.quarterTurn, 175);
            }

            VoxelRenderer3D::DrawBoundsBox(ComputeBlocksBounds(rotated), voxelSize, GetColor(95, 255, 165), false);
        }
    }

    VoxelRotateGizmo::Draw(center, radius, m_rotateGizmo);
}

} // namespace Core3D
