#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelImportSession.h"

#include "DxLib.h"
#include "core3d/DxRenderUtil.h"
#include "core3d/ModelImportPreviewDraw.h"
#include "core3d/ModelRenderer.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelRenderer3D.h"
#include <algorithm>
#include <cmath>

namespace Core3D {

namespace {

constexpr float kDefaultCameraDistance = 2.75f;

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
    m_footprint = BlockFootprint{};
    m_transformCacheValid = false;

    if (m_model->hasBounds) {
        m_transform = ModelPlacement::ComputeAutoFitTransform(
            m_model->boundsMin, m_model->boundsMax, true, 1.0f, m_footprint);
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
    m_footprint = def.footprint.Sanitized();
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

const Mat4& ModelImportSession::GetCachedLocalMatrix() const {
    SyncTransformCache();
    return m_cachedLocalMatrix;
}

bool ModelImportSession::GetCachedTransformedBounds(Vec3& outMin, Vec3& outMax) const {
    if (!m_model || !m_model->hasBounds) {
        return false;
    }
    SyncTransformCache();
    outMin = m_cachedBoundsMin;
    outMax = m_cachedBoundsMax;
    return true;
}

void ModelImportSession::ResetCamera() {
    const BlockFootprint fp = m_footprint.Sanitized();
    const float fx = static_cast<float>(fp.x);
    const float fy = static_cast<float>(fp.y);
    const float fz = static_cast<float>(fp.z);
    const float diag = std::sqrt(fx * fx + fy * fy + fz * fz);
    const float dist = (std::max)(kDefaultCameraDistance, diag * 1.65f);
    m_camera.ResetTo(Vec3(0.0f, 0.0f, 0.0f), dist);
}

void ModelImportSession::SetFootprint(BlockFootprint footprint, bool autoRefit) {
    const BlockFootprint sanitized = footprint.Sanitized();
    if (sanitized == m_footprint) {
        return;
    }
    m_footprint = sanitized;
    if (autoRefit && m_model && m_model->hasBounds) {
        m_transform = ModelPlacement::ComputeAutoFitTransform(
            m_model->boundsMin, m_model->boundsMax, true, 1.0f, m_footprint);
    }
    ResetCamera();
}

void ModelImportSession::SyncInputAfterModal() {
    m_camera.ResetInputAnchor();
    m_input.SyncAfterModal();
}

void ModelImportSession::SetGizmoMode(ModelGizmoMode mode) {
    if (m_gizmo.isDragging) m_gizmo.CancelDrag();
    m_gizmo.mode = mode;
    m_gizmo.hoveredHandle = ModelGizmoHandle::None;
}

Vec3 ModelImportSession::ComputeGizmoPivot() const {
    if (m_gizmo.isDragging) {
        return (m_gizmo.mode == ModelGizmoMode::Translate)
            ? (m_gizmo.dragStartPivot + m_gizmo.dragCurrentDelta)
            : m_gizmo.dragStartPivot;
    }
    Vec3 tMin{}, tMax{};
    if (GetCachedTransformedBounds(tMin, tMax)) {
        return (tMin + tMax) * 0.5f;
    }
    return Vec3(m_transform.offsetX, m_transform.offsetY, m_transform.offsetZ);
}

float ModelImportSession::ComputeCurrentGizmoScale() const {
    if (m_gizmo.isDragging) return m_dragGizmoScale;
    Vec3 tMin{}, tMax{};
    const bool hasBounds = GetCachedTransformedBounds(tMin, tMax);
    return ModelTransformGizmo::ComputeGizmoScale(tMin, tMax, hasBounds);
}

Vec3 ModelImportSession::GetModelSourceCenter() const {
    return (m_model && m_model->hasBounds)
        ? ((m_model->boundsMin + m_model->boundsMax) * 0.5f)
        : Vec3(0.0f, 0.0f, 0.0f);
}

void ModelImportSession::ApplyAutoFit(bool alignBottom, float targetExtentRatio) {
    if (!m_model || !m_model->hasBounds) {
        return;
    }
    m_transform = ModelPlacement::ComputeAutoFitTransform(
        m_model->boundsMin, m_model->boundsMax, alignBottom, targetExtentRatio, m_footprint);
}

void ModelImportSession::FitMaxDimensionTo(float targetExtent) {
    if (!m_model || !m_model->hasBounds) {
        return;
    }
    Vec3 curMin{}, curMax{};
    ModelPlacement::ComputeTransformedBounds(m_model->boundsMin, m_model->boundsMax, m_transform, curMin, curMax);
    const float maxDim = std::max({ curMax.x - curMin.x, curMax.y - curMin.y, curMax.z - curMin.z });
    if (maxDim <= 1e-6f) {
        return;
    }
    const float ratio = std::clamp(targetExtent, 0.05f, 256.0f) / maxDim;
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
    ModelPlacement::AlignToBlockSlot(
        m_model->boundsMin, m_model->boundsMax, m_transform, slotX, slotY, slotZ, m_footprint);
}

void ModelImportSession::Update(bool allowMouseInput, bool allowKeyboardInput) {
    if (!m_active) return;

    m_input.Poll(allowMouseInput, allowKeyboardInput);
    const bool allowCamera = !m_gizmo.isDragging;
    m_camera.Update(
        m_input,
        allowCamera && m_input.CanUseRightMouse(),
        allowCamera && m_input.CanUseMiddleMouse(),
        allowCamera && m_input.IsMouseAllowed());
    m_camera.ApplyToDxLib();

    const int mouseX = m_input.GetMouseX();
    const int mouseY = m_input.GetMouseY();

    bool consumedEscape = false;
    if (m_gizmo.isDragging) {
        const bool cancelByRight = m_input.IsRightMouseJustPressed();
        const bool cancelByEsc = allowKeyboardInput && m_input.IsKeyJustPressed(EditorKey::Escape);
        if (cancelByRight || cancelByEsc) {
            m_transform = m_gizmo.dragStartTransform;
            m_gizmo.CancelDrag();
            consumedEscape = cancelByEsc;
        }
        else if (!m_input.IsLeftMouseDown()) {
            m_gizmo.CancelDrag();
        }
        else {
            ModelTransformGizmo::UpdateDrag(m_gizmo, m_dragGizmoScale, m_camera, mouseX, mouseY, m_transform);
        }
    }
    else if (m_input.IsMouseAllowed() && m_gizmo.mode != ModelGizmoMode::None) {
        const Vec3 pivot = ComputeGizmoPivot();
        const float gizmoScale = ComputeCurrentGizmoScale();
        float hitAngle = 0.0f;
        m_gizmo.hoveredHandle = ModelTransformGizmo::HitTest(
            m_camera, m_gizmo.mode, pivot, gizmoScale, mouseX, mouseY, &hitAngle);
        if (m_input.IsLeftMouseJustPressed() && m_gizmo.hoveredHandle != ModelGizmoHandle::None) {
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
        if (m_input.IsKeyJustPressed(EditorKey::Escape) && !consumedEscape) m_cancelRequested = true;
        if (m_input.IsKeyJustPressed(EditorKey::R)) ResetCamera();
        if (m_input.IsKeyJustPressed(EditorKey::W)) SetGizmoMode(ModelGizmoMode::Translate);
        if (m_input.IsKeyJustPressed(EditorKey::E)) SetGizmoMode(ModelGizmoMode::Rotate);
        if (m_input.IsKeyJustPressed(EditorKey::Q)) SetGizmoMode(ModelGizmoMode::None);
    }
}

void ModelImportSession::RenderScene() const {
    if (!m_active || !m_model) {
        return;
    }

    m_camera.ApplyToDxLib();
    VoxelRenderer3D::Begin3DPass(m_ambientBrightness);

    if (m_showSubGrid) {
        ModelImportPreviewDraw::DrawPreviewGrid(m_footprint);
    }
    if (m_showAdjacentGuides) {
        ModelImportPreviewDraw::DrawAdjacentBlockGuides(m_footprint);
    }

    ModelRenderer::DrawTransformed(*m_model, GetCachedLocalMatrix());

    if (m_showModelBounds) {
        Vec3 tMin{}, tMax{};
        if (GetCachedTransformedBounds(tMin, tMax)) {
            ScopedLighting noLight(false);
            const unsigned int bColor = GetColor(255, 175, 55);
            DrawCube3D(ToDxVec(tMin), ToDxVec(tMax), bColor, bColor, FALSE);
        }
    }

    if (m_showBlockBox) {
        ModelImportPreviewDraw::DrawFootprintFrame(m_footprint);
    }
    if (m_showAxesAndFront) {
        ModelImportPreviewDraw::DrawAxesAndFrontArrow(m_footprint);
    }
    if (m_gizmo.mode != ModelGizmoMode::None) {
        ModelTransformGizmo::Draw(
            ComputeGizmoPivot(), ComputeCurrentGizmoScale(), m_camera.GetPosition(), m_gizmo);
    }

    VoxelRenderer3D::End3DPass();
}

} // namespace Core3D

