#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include <algorithm>

namespace Core3D {

const char* ToolModeToDisplayName(VoxelToolMode mode) {
    switch (mode) {
        case VoxelToolMode::Place:  return "Place";
        case VoxelToolMode::Select: return "Select";
        case VoxelToolMode::Fill:   return "Fill (3D Box/Plane)";
        case VoxelToolMode::Move:   return "Move";
        case VoxelToolMode::Paste:  return "Paste";
    }
    return "Place";
}

const char* FillStepToDisplayName(FillSelectionStep step) {
    switch (step) {
        case FillSelectionStep::Idle:          return "1/3: Pick Origin";
        case FillSelectionStep::SelectPlaneXZ: return "2/3: Pick Plane XZ";
        case FillSelectionStep::SelectHeightY: return "3/3: Pick Height Y";
        case FillSelectionStep::Ready:         return "Ready (Enter to Apply)";
    }
    return "1/3: Pick Origin";
}

VoxelEditor3D::VoxelEditor3D() {
    m_camera.Reset();
}

void VoxelEditor3D::Update(bool allowMouseInput, bool allowKeyboardInput) {
    const int mouseButtons = GetMouseInput();
    const bool leftDown = (mouseButtons & MOUSE_INPUT_LEFT) != 0;
    const bool rightDown = (mouseButtons & MOUSE_INPUT_RIGHT) != 0;

    if (!leftDown) {
        m_suppressLeftUntilRelease = false;
    }
    if (!rightDown) {
        m_suppressRightUntilRelease = false;
    }

    if (!allowMouseInput) {
        if (leftDown) {
            m_suppressLeftUntilRelease = true;
        }
        if (rightDown && !m_prevRightMouse) {
            m_suppressRightUntilRelease = true;
        }
    }

    const bool canUseLeftMouse = allowMouseInput && !m_suppressLeftUntilRelease;
    const bool canUseRightMouse = !m_suppressRightUntilRelease && (allowMouseInput || m_prevRightMouse);

    // On right mouse press, smoothly re-center on the selected block(s) if panned away.
    if (canUseRightMouse && rightDown && !m_prevRightMouse) {
        FocusCameraOnSelection();
    }
    m_prevRightMouse = rightDown;

    m_camera.Update(canUseRightMouse);
    m_camera.ApplyToDxLib();

    if (allowMouseInput) {
        UpdateHoverTarget();
    }
    else {
        m_hoverHit.reset();
        m_hoverPlaceCoord.reset();
        m_fillHoverPlaneCoord.reset();
        m_fillHoverHeightY.reset();
    }

    UpdateKeyStates(allowKeyboardInput);
    m_isShiftHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LSHIFT] || m_currKeys[KEY_INPUT_RSHIFT]);
    m_isCtrlHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LCONTROL] || m_currKeys[KEY_INPUT_RCONTROL]);

    if (allowKeyboardInput) {
        HandleKeyboardShortcuts();
    }
    if (allowMouseInput) {
        m_camera.ApplyToDxLib();
        UpdateHoverTarget();
    }

    if (canUseLeftMouse) {
        HandleMouseActions();
    }
    else {
        m_prevLeftMouse = leftDown;
    }

    UpdateMoveToolDrag(canUseLeftMouse, leftDown);

    if (allowMouseInput) {
        m_camera.ApplyToDxLib();
        UpdateHoverTarget();
    }
}

void VoxelEditor3D::UpdateKeyStates(bool /*allowKeyboardInput*/) {
    m_prevKeys = m_currKeys;
    char keyBuf[256] = {};
    if (GetHitKeyStateAll(keyBuf) == 0) {
        for (size_t i = 0; i < 256; ++i) {
            m_currKeys[i] = (keyBuf[i] != 0);
        }
    }
    else {
        m_currKeys.fill(false);
    }
}

bool VoxelEditor3D::IsKeyJustPressed(int keyCode) const {
    if (keyCode < 0 || keyCode >= 256) {
        return false;
    }
    return m_currKeys[static_cast<size_t>(keyCode)] &&
           !m_prevKeys[static_cast<size_t>(keyCode)];
}

bool VoxelEditor3D::IsLeftMouseJustPressed() {
    bool now = (GetMouseInput() & MOUSE_INPUT_LEFT) != 0;
    bool triggered = now && !m_prevLeftMouse;
    m_prevLeftMouse = now;
    return triggered;
}

void VoxelEditor3D::UpdateHoverTarget() {
    int mx = 0;
    int my = 0;
    GetMousePoint(&mx, &my);

    Ray3D ray = m_camera.ScreenToRay(mx, my);
    m_hoverHit = RaycastVoxelMap(ray, m_voxelMap, m_activeLayerY);

    if (m_hoverHit) {
        if (m_hoverHit->adjacentCoord.y >= m_activeLayerY) {
            m_hoverPlaceCoord = m_hoverHit->adjacentCoord;
        }
        else {
            m_hoverPlaceCoord = std::nullopt;
        }
    }
    else {
        m_hoverPlaceCoord = RaycastEditPlane(
            ray,
            m_activeLayerY,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
    }

    if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectPlaneXZ) {
        m_fillHoverPlaneCoord = RaycastHorizontalPlaneAtOrigin(
            ray,
            m_fillCornerA,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
        m_fillHoverHeightY.reset();
    }
    else if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectHeightY) {
        m_fillHoverPlaneCoord.reset();
        m_fillHoverHeightY = RaycastVerticalHeight(
            ray,
            m_fillCornerA,
            m_fillCornerB,
            m_fillVerticalUseXY,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
    }
    else {
        m_fillHoverPlaneCoord.reset();
        m_fillHoverHeightY.reset();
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
    m_fillHoverPlaneCoord.reset();
    m_fillHoverHeightY.reset();
    m_selectHoverEndCoord.reset();
}

void VoxelEditor3D::ResetCameraAndSelection() {
    ClearSelection(true);
    m_camera.Reset();
    m_statusMessage = "Camera & selection reset";
}

void VoxelEditor3D::SetToolMode(VoxelToolMode mode) {
    if (mode == VoxelToolMode::Paste && m_clipboard.IsEmpty()) {
        m_statusMessage = "Clipboard is empty (copy blocks first with Ctrl+C)";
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
        m_statusMessage = "Tool: Move (select blocks first with Select or Ctrl+Click)";
    }
    else {
        m_statusMessage = std::string("Tool: ") + ToolModeToDisplayName(mode);
    }
}

void VoxelEditor3D::SetSelectedBlockIndex(size_t idx) {
    const auto& defs = m_registry.GetAll();
    if (!defs.empty()) {
        m_selectedBlockIndex = std::min(idx, defs.size() - 1);
    }
}

} // namespace Core3D
