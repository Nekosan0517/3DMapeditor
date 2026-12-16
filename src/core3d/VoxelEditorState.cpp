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
    snap.fill = m_fillTool.state;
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
    m_fillTool.state = snapshot.fill;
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
    const size_t idx = (std::min)(m_selectedBlockIndex, defs.size() - 1);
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

bool VoxelEditor3D::CommitMapMutations(
    std::string label,
    const std::vector<VoxelBlock>& addedOrReplaced,
    const std::vector<VoxelCoord>& removedCoords,
    const std::function<void(VoxelEditorStateSnapshot&)>& mutateAfterState) {

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        label,
        m_voxelMap,
        addedOrReplaced,
        removedCoords);
    if (!cmd) {
        return false;
    }
    return CommitStateChange(std::move(label), std::move(cmd), mutateAfterState);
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

void VoxelEditor3D::ReplaceSelectionInSnapshot(
    VoxelEditorStateSnapshot& state,
    const std::vector<VoxelBlock>& blocks,
    const std::optional<VoxelBounds>& boxBounds) {

    VoxelSelection nextSel;
    for (const auto& b : blocks) {
        nextSel.AddBlock(b.coord);
    }
    if (boxBounds) {
        nextSel.SetBox(boxBounds->min, boxBounds->max);
    }
    state.selection = nextSel.CaptureSnapshot();
    state.isSelectingBoxSecondCorner = false;
}

void VoxelEditor3D::ResetEditorSessionState() {
    m_history.Clear();
    ClearSelection(false);
    ResetFillCorners(false);
    CancelTransientToolStates();
}

void VoxelEditor3D::ResetMoveDragState() {
    m_moveTool.Reset();
    m_previewCache.InvalidateMove();
}

void VoxelEditor3D::CancelTransientToolStates() {
    ResetMoveDragState();
    CloseRotateGizmo();
    m_fillTool.ClearHover();
    m_selectHoverEndCoord.reset();
    m_previewCache.InvalidateAll();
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
        (m_fillTool.state.step == FillSelectionStep::SelectPlaneXZ ||
         m_fillTool.state.step == FillSelectionStep::SelectHeightY)) {
        m_fillTool.state.Reset();
    }
    m_toolMode = mode;
    if (mode == VoxelToolMode::Move && !m_selection.HasSelectedBlocks()) {
        m_statusMessage = "ツール: 移動 (先に選択 / 範囲選択ツールで選択)";
    }
    else if (mode == VoxelToolMode::Rotate) {
        if (!m_selection.HasSelectedBlocks()) {
            m_statusMessage = "ツール: 回転 (ブロックをクリックして選択)";
        }
        else if (!CanRotateCurrentSelection()) {
            m_statusMessage = "ツール: 回転 (選択中のブロックは向き非対応です / 複数選択で塊回転可)";
        }
        else {
            m_statusMessage = "ツール: 回転 (赤X/緑Y/青Zリングを左ドラッグで90°回転)";
        }
    }
    else {
        m_statusMessage = std::string("ツール: ") + ToolModeToDisplayName(mode);
    }
}

void VoxelEditor3D::SetSelectedBlockIndex(size_t idx) {
    const auto& defs = m_registry.GetAll();
    if (!defs.empty()) {
        m_selectedBlockIndex = (std::min)(idx, defs.size() - 1);
    }
    if (!IsSelectedBlockOrientable() && m_rotateOverlay.active && m_rotateOverlay.isPlacementTarget) {
        CloseRotateGizmo();
    }
}

bool VoxelEditor3D::ApplyHistoryStep(bool isUndo) {
    const bool canRun = isUndo ? m_history.CanUndo() : m_history.CanRedo();
    if (!canRun) {
        m_statusMessage = isUndo ? "Undoできる操作がありません" : "Redoできる操作がありません";
        return false;
    }
    const std::string label = isUndo ? m_history.GetUndoLabel() : m_history.GetRedoLabel();
    const bool succeeded = isUndo ? m_history.Undo(m_voxelMap) : m_history.Redo(m_voxelMap);
    if (succeeded) {
        m_statusMessage = std::string(isUndo ? "Undo: " : "Redo: ") + label;
        return true;
    }
    return false;
}

bool VoxelEditor3D::Undo() { return ApplyHistoryStep(true); }

bool VoxelEditor3D::Redo() { return ApplyHistoryStep(false); }

} // namespace Core3D
