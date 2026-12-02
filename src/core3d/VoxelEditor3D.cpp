#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/VoxelEditorUI.h"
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
        if (rightDown) {
            m_suppressRightUntilRelease = true;
        }
    }

    const bool canUseLeftMouse = allowMouseInput && !m_suppressLeftUntilRelease;
    const bool canUseRightMouse = allowMouseInput && !m_suppressRightUntilRelease;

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
        m_fillVerticalUseXY = ShouldUseXYVerticalPlane(m_camera);
        const VoxelCoord verticalAnchor{ m_fillCornerB.x, m_fillCornerA.y, m_fillCornerB.z };
        m_fillHoverHeightY = RaycastVerticalHeight(
            ray,
            verticalAnchor,
            m_fillVerticalUseXY,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
    }
    else {
        m_fillHoverPlaneCoord.reset();
        m_fillHoverHeightY.reset();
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
    return snap;
}

void VoxelEditor3D::RestoreEditorStateSnapshot(const VoxelEditorStateSnapshot& snapshot) {
    CancelTransientToolStates();
    m_selection.RestoreSnapshot(snapshot.selection);
    m_selection.PruneMissingBlocks(m_voxelMap);
    m_isSelectingBoxSecondCorner = snapshot.isSelectingBoxSecondCorner;
    m_fillStep = snapshot.fill.step;
    m_fillCornerA = snapshot.fill.cornerA;
    m_fillCornerB = snapshot.fill.cornerB;
    m_fillShape = snapshot.fill.shape;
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

    auto cmd = std::make_unique<VoxelStateCommand>(
        std::move(label),
        std::move(mapCmd),
        [this, afterState]() { RestoreEditorStateSnapshot(afterState); },
        [this, beforeState]() { RestoreEditorStateSnapshot(beforeState); });

    return m_history.Execute(std::move(cmd), m_voxelMap);
}

void VoxelEditor3D::CancelTransientToolStates() {
    m_isDraggingMove = false;
    m_moveDragPlaneY = 0;
    m_moveStartCoord = { 0, 0, 0 };
    m_moveDelta = { 0, 0, 0 };
    m_fillHoverPlaneCoord.reset();
    m_fillHoverHeightY.reset();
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
    if (mode == VoxelToolMode::Move && !m_selection.HasSelectedBlocks() && !m_selection.HasBox()) {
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

void VoxelEditor3D::RenderScene(int /*screenWidth*/, int /*screenHeight*/) {
    m_camera.ApplyToDxLib();

    VoxelRenderer3D::Begin3DPass();

    const float voxelSize = m_voxelMap.GetVoxelSize();
    if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectPlaneXZ) {
        VoxelRenderer3D::DrawFillOriginGrid(m_fillCornerA, voxelSize, m_renderOptions);
    }
    else if (m_toolMode == VoxelToolMode::Fill && m_fillStep == FillSelectionStep::SelectHeightY) {
        VoxelRenderer3D::DrawFillOriginGrid(m_fillCornerA, voxelSize, m_renderOptions);
        const VoxelCoord verticalAnchor{ m_fillCornerB.x, m_fillCornerA.y, m_fillCornerB.z };
        const int previewY = m_fillHoverHeightY.value_or(m_fillCornerA.y);
        VoxelRenderer3D::DrawFillVerticalGrid(
            verticalAnchor,
            previewY,
            m_fillVerticalUseXY,
            voxelSize,
            m_renderOptions);
    }
    else {
        VoxelRenderer3D::DrawGrid(m_activeLayerY, voxelSize, m_renderOptions);
    }
    VoxelRenderer3D::DrawVoxelMap(m_voxelMap, m_registry, m_modelCache, m_renderOptions);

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
                false,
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
            const auto& defs = m_registry.GetAll();
            bool hasOrient = (!defs.empty() && m_selectedBlockIndex < defs.size())
                ? defs[m_selectedBlockIndex].hasOrientation
                : false;

            VoxelRenderer3D::DrawHoverPreview(
                *m_hoverPlaceCoord,
                m_placementFacing,
                m_placementTurn,
                hasOrient,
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
