#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include <algorithm>

namespace Core3D {

VoxelEditorStateSnapshot VoxelEditor3D::CaptureEditorStateSnapshot() const {
    VoxelEditorStateSnapshot snap;
    snap.toolMode = m_toolMode;
    snap.selection = m_selection.CaptureSnapshot();
    snap.isSelectingBoxSecondCorner = m_isSelectingBoxSecondCorner;
    snap.fill.step = m_fillStep;
    snap.fill.cornerA = m_fillCornerA;
    snap.fill.cornerB = m_fillCornerB;
    snap.fill.shape = m_fillShape;
    snap.fill.verticalUseXY = m_fillVerticalUseXY;
    return snap;
}

void VoxelEditor3D::RestoreEditorStateSnapshot(const VoxelEditorStateSnapshot& snapshot) {
    CancelTransientToolStates();
    m_selection.RestoreSnapshot(snapshot.selection);
    m_selection.PruneMissingBlocks(m_voxelMap);
    m_isSelectingBoxSecondCorner = snapshot.isSelectingBoxSecondCorner;
    if (m_isSelectingBoxSecondCorner) {
        m_selectHoverEndCoord = m_selection.GetBoxAnchorA();
    }
    m_fillStep = snapshot.fill.step;
    m_fillCornerA = snapshot.fill.cornerA;
    m_fillCornerB = snapshot.fill.cornerB;
    m_fillShape = snapshot.fill.shape;
    m_fillVerticalUseXY = snapshot.fill.verticalUseXY;
    if (snapshot.toolMode == VoxelToolMode::Paste && m_clipboard.IsEmpty()) {
        m_toolMode = VoxelToolMode::Place;
    }
    else {
        m_toolMode = snapshot.toolMode;
    }
}

bool VoxelEditor3D::ExecuteWithStateHistory(
    std::string label,
    std::unique_ptr<VoxelBatchCommand> mapCmd,
    const VoxelEditorStateSnapshot& beforeState,
    const VoxelEditorStateSnapshot& afterState) {

    if (!mapCmd && beforeState == afterState) {
        return false;
    }

    if (label.empty() && mapCmd) {
        label = mapCmd->GetLabel();
    }

    auto cmd = std::make_unique<VoxelStateCommand>(
        std::move(label),
        std::move(mapCmd),
        [this, afterState]() { RestoreEditorStateSnapshot(afterState); },
        [this, beforeState]() { RestoreEditorStateSnapshot(beforeState); });

    return m_history.Execute(std::move(cmd), m_voxelMap);
}

const BlockDefinition* VoxelEditor3D::GetSelectedBlockDefinition() const {
    const auto& defs = m_registry.GetAll();
    if (defs.empty()) {
        return nullptr;
    }
    const size_t idx = std::min(m_selectedBlockIndex, defs.size() - 1);
    return &defs[idx];
}

bool VoxelEditor3D::CommitStateChange(
    std::string label,
    std::unique_ptr<VoxelBatchCommand> mapCmd,
    const std::function<void(VoxelEditorStateSnapshot&)>& mutateAfterState) {

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    if (mutateAfterState) {
        mutateAfterState(afterState);
    }
    return ExecuteWithStateHistory(std::move(label), std::move(mapCmd), beforeState, afterState);
}

void VoxelEditor3D::ModifySelectionSnapshot(
    VoxelSelectionSnapshot& snapshot,
    const std::function<void(VoxelSelection&)>& mutator) {

    VoxelSelection nextSel;
    nextSel.RestoreSnapshot(snapshot);
    if (mutator) {
        mutator(nextSel);
    }
    snapshot = nextSel.CaptureSnapshot();
}

void VoxelEditor3D::ClearSelectionInSnapshot(VoxelEditorStateSnapshot& state) {
    state.selection = {};
    state.isSelectingBoxSecondCorner = false;
}

void VoxelEditor3D::ResetEditorSessionState() {
    m_history.Clear();
    ClearSelection(false);
    ResetFillCorners(false);
    CancelTransientToolStates();
}

void VoxelEditor3D::CancelTransientToolStates() {
    m_isDraggingMove = false;
    m_moveDragPlaneY = 0;
    m_moveStartCoord = { 0, 0, 0 };
    m_moveDelta = { 0, 0, 0 };
    CloseRotateGizmo();
    m_fillHoverPlaneCoord.reset();
    m_fillHoverHeightY.reset();
    m_selectHoverEndCoord.reset();
}

void VoxelEditor3D::ResetCameraAndSelection() {
    ClearSelection(true);
    ResetCameraToDefault();
    m_statusMessage = "視点と選択をリセットしました";
}

void VoxelEditor3D::SetToolMode(VoxelToolMode mode) {
    if (mode == VoxelToolMode::Paste && m_clipboard.IsEmpty()) {
        m_statusMessage = "クリップボードが空です (先に Ctrl+C でコピー)";
        return;
    }
    CancelTransientToolStates();
    if (m_isSelectingBoxSecondCorner) {
        m_selection.ClearBox();
        m_isSelectingBoxSecondCorner = false;
    }
    if (mode != VoxelToolMode::Fill &&
        (m_fillStep == FillSelectionStep::SelectPlaneXZ ||
         m_fillStep == FillSelectionStep::SelectHeightY)) {
        m_fillStep = FillSelectionStep::Idle;
        m_fillCornerA = { 0, 0, 0 };
        m_fillCornerB = { 0, 0, 0 };
    }
    m_toolMode = mode;
    if (mode == VoxelToolMode::Move && !m_selection.HasSelectedBlocks()) {
        m_statusMessage = "ツール: 移動 (先に選択 / 範囲選択ツールで選択)";
    }
    else if (mode == VoxelToolMode::Rotate) {
        m_statusMessage = m_selection.HasSelectedBlocks()
            ? "ツール: 回転 (赤X/緑Y/青Zリングを左ドラッグで90°回転)"
            : "ツール: 回転 (ブロックをクリックして選択)";
    }
    else {
        m_statusMessage = std::string("ツール: ") + ToolModeToDisplayName(mode);
    }
}

void VoxelEditor3D::SetSelectedBlockIndex(size_t idx) {
    const auto& defs = m_registry.GetAll();
    if (!defs.empty()) {
        m_selectedBlockIndex = std::min(idx, defs.size() - 1);
    }
}

} // namespace Core3D
