#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include <algorithm>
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
    m_isAltHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LALT] || m_currKeys[KEY_INPUT_RALT]);

    auto captureHoverSignature = [this]() {
        const VECTOR pos = m_camera.GetPosition();
        const VECTOR tgt = m_camera.GetTarget();
        return std::tuple{
            m_voxelMap.GetMutationVersion(),
            m_activeLayerY,
            m_toolMode,
            m_fillStep,
            m_fillCornerA,
            m_fillCornerB,
            pos.x, pos.y, pos.z,
            tgt.x, tgt.y, tgt.z
        };
    };

    auto prevHoverSig = captureHoverSignature();
    if (allowKeyboardInput) {
        HandleKeyboardShortcuts();
    }
    if (allowMouseInput) {
        const auto nextSig = captureHoverSignature();
        if (nextSig != prevHoverSig) {
            m_camera.ApplyToDxLib();
            UpdateHoverTarget();
            prevHoverSig = nextSig;
        }
    }

    if (canUseLeftMouse) {
        HandleMouseActions();
    }
    else {
        m_prevLeftMouse = leftDown;
    }

    UpdateMoveToolDrag(canUseLeftMouse, leftDown);
    UpdateRotateGizmoHoverAndDrag(allowMouseInput, canUseLeftMouse, leftDown);

    if (allowMouseInput && captureHoverSignature() != prevHoverSig) {
        m_camera.ApplyToDxLib();
        UpdateHoverTarget();
    }
}

void VoxelEditor3D::UpdateKeyStates(bool /*allowKeyboardInput*/) {
    m_prevKeys = m_currKeys;
    char keyBuf[256] = {};
    if (GetHitKeyStateAll(keyBuf) == 0) {
        for (size_t i = 0; i < 256; ++i) { m_currKeys[i] = (keyBuf[i] != 0); }
    }
    else { m_currKeys.fill(false); }
}

bool VoxelEditor3D::IsKeyJustPressed(int keyCode) const {
    return (keyCode >= 0 && keyCode < 256) &&
           m_currKeys[static_cast<size_t>(keyCode)] &&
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
        if (m_hoverHit->adjacentCoord.y >= m_activeLayerY && IsCoordEditable(m_hoverHit->adjacentCoord)) {
            m_hoverPlaceCoord = m_hoverHit->adjacentCoord;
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
            m_renderOptions.gridHalfExtent);
        if (planeHit && IsCoordEditable(*planeHit)) {
            m_hoverPlaceCoord = *planeHit;
        }
        else {
            m_hoverPlaceCoord = std::nullopt;
        }
    }

    if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectPlaneXZ) {
        m_fillHoverPlaneCoord = RaycastHorizontalPlaneAtOrigin(
            ray,
            m_fillCornerA,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
        if (m_fillHoverPlaneCoord) {
            m_fillHoverPlaneCoord = ClampCoordToEditBounds(*m_fillHoverPlaneCoord);
        }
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
        if (m_fillHoverHeightY) {
            m_fillHoverHeightY = ClampLayerY(*m_fillHoverHeightY);
        }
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
