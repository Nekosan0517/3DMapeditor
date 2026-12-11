#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelImportSession.h"

#include "DxLib.h"
#include "core3d/DxRenderUtil.h"
#include "core3d/ModelRenderer.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelRenderer3D.h"
#include <algorithm>
#include <cmath>

namespace Core3D {

namespace {

constexpr float kDefaultCameraDistance = 2.75f;

void DrawPreviewGrid() {
    ScopedLighting noLight(false);
    const float y = -0.501f;

    // Outer 3x3 unit-block ground reference grid
    const unsigned int outerColor = GetColor(68, 74, 86);
    for (int i = -1; i <= 2; ++i) {
        const float p = static_cast<float>(i) - 0.5f;
        DrawLine3D(VGet(p, y, -1.5f), VGet(p, y, 1.5f), outerColor);
        DrawLine3D(VGet(-1.5f, y, p), VGet(1.5f, y, p), outerColor);
    }

    // Inner 4x4 sub-grid inside the unit block [-0.5, +0.5] (0.25-block increments)
    const unsigned int subColor = GetColor(95, 130, 155);
    const unsigned int centerColor = GetColor(135, 195, 225);
    for (int i = -2; i <= 2; ++i) {
        const float p = static_cast<float>(i) * 0.25f;
        const unsigned int col = (i == 0) ? centerColor : subColor;
        DrawLine3D(VGet(p, y + 0.002f, -0.5f), VGet(p, y + 0.002f, 0.5f), col);
        DrawLine3D(VGet(-0.5f, y + 0.002f, p), VGet(0.5f, y + 0.002f, p), col);
    }
}

void DrawAdjacentBlockGuides() {
    ScopedLighting noLight(false);
    const unsigned int guideColor = GetColor(72, 82, 96);
    // Neighbor block to -X and floor block below -Y for intuitive scale comparison
    DrawCube3D(VGet(-1.5f, -0.5f, -0.5f), VGet(-0.5f, 0.5f, 0.5f), guideColor, guideColor, FALSE);
    DrawCube3D(VGet(-0.5f, -1.5f, -0.5f), VGet(0.5f, -0.5f, 0.5f), guideColor, guideColor, FALSE);
}

void DrawUnitBlockFrame() {
    ScopedLighting noLight(false);
    {
        ScopedZWrite noZWrite(false);
        ScopedBlendMode blend(DX_BLENDMODE_ALPHA, 36);
        const unsigned int fillColor = GetColor(70, 210, 255);
        DrawCube3D(VGet(-0.5f, -0.5f, -0.5f), VGet(0.5f, 0.5f, 0.5f), fillColor, GetColor(0, 0, 0), TRUE);
    }
    const unsigned int edgeColor = GetColor(80, 230, 255);
    DrawCube3D(VGet(-0.5f, -0.5f, -0.5f), VGet(0.5f, 0.5f, 0.5f), edgeColor, edgeColor, FALSE);
}

void DrawAxesAndFrontArrow() {
    ScopedLighting noLight(false);
    const VECTOR o = VGet(0.0f, -0.498f, 0.0f);
    DrawLine3D(o, VGet(0.75f, o.y, 0.0f), GetColor(245, 90, 90));   // +X
    DrawLine3D(o, VGet(0.0f, 0.75f, 0.0f), GetColor(95, 235, 115)); // +Y
    DrawLine3D(o, VGet(0.0f, o.y, 0.75f), GetColor(95, 160, 255));  // +Z

    // Bright yellow front (+Z) indicator outside the +Z face
    const unsigned int frontColor = GetColor(255, 225, 75);
    const float y = -0.495f;
    DrawLine3D(VGet(0.0f, y, 0.52f), VGet(0.0f, y, 0.92f), frontColor);
    DrawLine3D(VGet(0.0f, y, 0.92f), VGet(-0.14f, y, 0.76f), frontColor);
    DrawLine3D(VGet(0.0f, y, 0.92f), VGet(0.14f, y, 0.76f), frontColor);
}

} // namespace

ModelImportSession::ModelImportSession() {
    ResetCamera();
}

bool ModelImportSession::OpenForNewModel(
    const std::string& filePath,
    ModelCache& modelCache,
    std::string* outError) {

    auto loaded = modelCache.GetOrLoad(filePath, outError);
    if (!loaded) {
        return false;
    }

    m_model = std::move(loaded);
    m_modelPath = filePath;
    const auto fsPath = PathUtils::PathFromUtf8(filePath);
    m_modelFileName = PathUtils::PathToUtf8(fsPath.filename());
    m_displayName = PathUtils::PathToUtf8(fsPath.stem());
    m_editingBlockId.clear();
    m_sourceKind = BlockSourceKind::ExternalModel;
    m_transformCacheValid = false;

    if (m_model->hasBounds) {
        m_transform = ModelPlacement::ComputeAutoFitTransform(
            m_model->boundsMin, m_model->boundsMax, true, 1.0f);
    }
    else {
        m_transform = ModelPlacementTransform{};
    }

    m_active = true;
    m_cancelRequested = false;
    m_gizmo.Reset();
    m_gizmo.mode = ModelGizmoMode::Translate;
    ResetCamera();
    SyncInputAfterModal();
    return true;
}

bool ModelImportSession::OpenForExistingBlock(
    const BlockDefinition& def,
    ModelCache& modelCache,
    std::string* outError) {

    if (def.defaultModelPath.empty()) {
        if (outError) {
            *outError = "モデルパスが設定されていません";
        }
        return false;
    }

    auto loaded = modelCache.GetOrLoad(def.defaultModelPath, outError);
    if (!loaded) {
        return false;
    }

    m_model = std::move(loaded);
    m_modelPath = def.defaultModelPath;
    m_modelFileName = PathUtils::PathToUtf8(PathUtils::PathFromUtf8(def.defaultModelPath).filename());
    m_displayName = def.displayName;
    m_editingBlockId = def.id;
    m_sourceKind = def.sourceKind;
    m_transform = ModelPlacement::Sanitize(def.modelTransform);
    m_transformCacheValid = false;

    m_active = true;
    m_cancelRequested = false;
    m_gizmo.Reset();
    m_gizmo.mode = ModelGizmoMode::Translate;
    ResetCamera();
    SyncInputAfterModal();
    return true;
}

void ModelImportSession::Close() {
    m_active = false;
    m_model.reset();
    m_modelPath.clear();
    m_modelFileName.clear();
    m_displayName.clear();
    m_editingBlockId.clear();
    m_cancelRequested = false;
    m_transformCacheValid = false;
    m_gizmo.Reset();
}

void ModelImportSession::SyncTransformCache() const {
    if (m_transformCacheValid && m_cachedTransform == m_transform) {
        return;
    }
    m_cachedTransform = m_transform;
    m_cachedLocalMatrix = ModelPlacement::BuildLocalMatrix(m_transform);
    if (m_model && m_model->hasBounds) {
        ModelPlacement::ComputeTransformedBounds(
            m_model->boundsMin, m_model->boundsMax, m_transform, m_cachedBoundsMin, m_cachedBoundsMax);
    }
    m_transformCacheValid = true;
}

const MATRIX& ModelImportSession::GetCachedLocalMatrix() const {
    SyncTransformCache();
    return m_cachedLocalMatrix;
}

bool ModelImportSession::GetCachedTransformedBounds(VECTOR& outMin, VECTOR& outMax) const {
    if (!m_model || !m_model->hasBounds) {
        return false;
    }
    SyncTransformCache();
    outMin = m_cachedBoundsMin;
    outMax = m_cachedBoundsMax;
    return true;
}

void ModelImportSession::ResetCamera() {
    m_camera.ResetTo(VGet(0.0f, 0.0f, 0.0f), kDefaultCameraDistance);
}

void ModelImportSession::SyncInputAfterModal() {
    m_camera.ResetInputAnchor();
    const int mouseInput = GetMouseInput();
    m_prevLeftMouseDown = ((mouseInput & MOUSE_INPUT_LEFT) != 0);
    m_prevRightMouseDown = ((mouseInput & MOUSE_INPUT_RIGHT) != 0);
    m_prevEscapeDown = (CheckHitKey(KEY_INPUT_ESCAPE) != 0);
    m_prevRDown = (CheckHitKey(KEY_INPUT_R) != 0);
    m_prevWDown = (CheckHitKey(KEY_INPUT_W) != 0);
    m_prevEDown = (CheckHitKey(KEY_INPUT_E) != 0);
    m_prevQDown = (CheckHitKey(KEY_INPUT_Q) != 0);
}

void ModelImportSession::SetGizmoMode(ModelGizmoMode mode) {
    if (m_gizmo.isDragging) m_gizmo.CancelDrag();
    m_gizmo.mode = mode;
    m_gizmo.hoveredHandle = ModelGizmoHandle::None;
}

VECTOR ModelImportSession::ComputeGizmoPivot() const {
    if (m_gizmo.isDragging) {
        return (m_gizmo.mode == ModelGizmoMode::Translate)
            ? VAdd(m_gizmo.dragStartPivot, m_gizmo.dragCurrentDelta)
            : m_gizmo.dragStartPivot;
    }
    VECTOR tMin{}, tMax{};
    if (GetCachedTransformedBounds(tMin, tMax)) {
        return VScale(VAdd(tMin, tMax), 0.5f);
    }
    return VGet(m_transform.offsetX, m_transform.offsetY, m_transform.offsetZ);
}

float ModelImportSession::ComputeCurrentGizmoScale() const {
    if (m_gizmo.isDragging) return m_dragGizmoScale;
    VECTOR tMin{}, tMax{};
    const bool hasBounds = GetCachedTransformedBounds(tMin, tMax);
    return ModelTransformGizmo::ComputeGizmoScale(tMin, tMax, hasBounds);
}

VECTOR ModelImportSession::GetModelSourceCenter() const {
    return (m_model && m_model->hasBounds)
        ? VScale(VAdd(m_model->boundsMin, m_model->boundsMax), 0.5f)
        : VGet(0.0f, 0.0f, 0.0f);
}

void ModelImportSession::ApplyAutoFit(bool alignBottom, float targetExtent) {
    if (!m_model || !m_model->hasBounds) {
        return;
    }
    m_transform = ModelPlacement::ComputeAutoFitTransform(
        m_model->boundsMin, m_model->boundsMax, alignBottom, targetExtent);
}

void ModelImportSession::FitMaxDimensionTo(float targetExtent) {
    if (!m_model || !m_model->hasBounds) {
        return;
    }
    VECTOR curMin{}, curMax{};
    ModelPlacement::ComputeTransformedBounds(m_model->boundsMin, m_model->boundsMax, m_transform, curMin, curMax);
    const float maxDim = std::max({ curMax.x - curMin.x, curMax.y - curMin.y, curMax.z - curMin.z });
    if (maxDim <= 1e-6f) {
        return;
    }
    const float ratio = std::clamp(targetExtent, 0.05f, 16.0f) / maxDim;
    m_transform.scaleX *= ratio;
    m_transform.scaleY *= ratio;
    m_transform.scaleZ *= ratio;
    m_transform = ModelPlacement::Sanitize(m_transform);
}

void ModelImportSession::ResetToOriginal() {
    m_transform = ModelPlacementTransform{};
}

void ModelImportSession::AlignToSlot(int slotX, int slotY, int slotZ) {
    if (!m_model || !m_model->hasBounds) {
        return;
    }
    ModelPlacement::AlignToBlockSlot(m_model->boundsMin, m_model->boundsMax, m_transform, slotX, slotY, slotZ);
}

void ModelImportSession::Update(bool allowMouseInput, bool allowKeyboardInput) {
    if (!m_active) return;

    const bool allowCamera = allowMouseInput && !m_gizmo.isDragging;
    m_camera.Update(allowCamera, allowCamera, allowCamera);
    m_camera.ApplyToDxLib();

    int mouseX = 0, mouseY = 0;
    GetMousePoint(&mouseX, &mouseY);
    const int mouseInput = GetMouseInput();
    const bool leftDown = ((mouseInput & MOUSE_INPUT_LEFT) != 0);
    const bool rightDown = ((mouseInput & MOUSE_INPUT_RIGHT) != 0);
    const bool escDown = (CheckHitKey(KEY_INPUT_ESCAPE) != 0);
    const bool rDown = (CheckHitKey(KEY_INPUT_R) != 0);
    const bool wDown = (CheckHitKey(KEY_INPUT_W) != 0);
    const bool eDown = (CheckHitKey(KEY_INPUT_E) != 0);
    const bool qDown = (CheckHitKey(KEY_INPUT_Q) != 0);

    bool consumedEscape = false;
    if (m_gizmo.isDragging) {
        const bool cancelByRight = (rightDown && !m_prevRightMouseDown);
        const bool cancelByEsc = (allowKeyboardInput && escDown && !m_prevEscapeDown);
        if (cancelByRight || cancelByEsc) {
            m_transform = m_gizmo.dragStartTransform;
            m_gizmo.CancelDrag();
            consumedEscape = cancelByEsc;
        }
        else if (!leftDown) {
            m_gizmo.CancelDrag();
        }
        else {
            ModelTransformGizmo::UpdateDrag(m_gizmo, m_dragGizmoScale, m_camera, mouseX, mouseY, m_transform);
        }
    }
    else if (allowMouseInput && m_gizmo.mode != ModelGizmoMode::None) {
        const VECTOR pivot = ComputeGizmoPivot();
        const float gizmoScale = ComputeCurrentGizmoScale();
        float hitAngle = 0.0f;
        m_gizmo.hoveredHandle = ModelTransformGizmo::HitTest(
            m_gizmo.mode, pivot, gizmoScale, mouseX, mouseY, &hitAngle);
        if (leftDown && !m_prevLeftMouseDown && m_gizmo.hoveredHandle != ModelGizmoHandle::None) {
            m_dragGizmoScale = gizmoScale;
            ModelTransformGizmo::BeginDrag(
                m_gizmo, m_gizmo.hoveredHandle, m_transform, pivot, GetModelSourceCenter(),
                m_dragGizmoScale, m_camera, mouseX, mouseY, hitAngle);
        }
    }
    else {
        m_gizmo.hoveredHandle = ModelGizmoHandle::None;
    }

    if (allowKeyboardInput && !m_gizmo.isDragging) {
        if (escDown && !m_prevEscapeDown && !consumedEscape) m_cancelRequested = true;
        if (rDown && !m_prevRDown) ResetCamera();
        if (wDown && !m_prevWDown) SetGizmoMode(ModelGizmoMode::Translate);
        if (eDown && !m_prevEDown) SetGizmoMode(ModelGizmoMode::Rotate);
        if (qDown && !m_prevQDown) SetGizmoMode(ModelGizmoMode::None);
    }

    m_prevLeftMouseDown = leftDown;
    m_prevRightMouseDown = rightDown;
    m_prevEscapeDown = escDown;
    m_prevRDown = rDown;
    m_prevWDown = wDown;
    m_prevEDown = eDown;
    m_prevQDown = qDown;
}

void ModelImportSession::RenderScene() const {
    if (!m_active || !m_model) {
        return;
    }

    m_camera.ApplyToDxLib();
    VoxelRenderer3D::Begin3DPass(m_ambientBrightness);

    if (m_showSubGrid) {
        DrawPreviewGrid();
    }
    if (m_showAdjacentGuides) {
        DrawAdjacentBlockGuides();
    }

    ModelRenderer::DrawTransformed(*m_model, GetCachedLocalMatrix());

    if (m_showModelBounds) {
        VECTOR tMin{}, tMax{};
        if (GetCachedTransformedBounds(tMin, tMax)) {
            ScopedLighting noLight(false);
            const unsigned int bColor = GetColor(255, 175, 55);
            DrawCube3D(tMin, tMax, bColor, bColor, FALSE);
        }
    }

    if (m_showBlockBox) {
        DrawUnitBlockFrame();
    }
    if (m_showAxesAndFront) {
        DrawAxesAndFrontArrow();
    }
    if (m_gizmo.mode != ModelGizmoMode::None) {
        ModelTransformGizmo::Draw(
            ComputeGizmoPivot(), ComputeCurrentGizmoScale(), m_camera.GetPosition(), m_gizmo);
    }

    VoxelRenderer3D::End3DPass();
}

} // namespace Core3D

