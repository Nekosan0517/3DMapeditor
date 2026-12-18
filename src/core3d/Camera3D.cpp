#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/Camera3D.h"

#include "core3d/GpuDevice.h"
#include <algorithm>
#include <cmath>

namespace Core3D {

namespace {

constexpr float kMinPitch = -1.48f;
constexpr float kMaxPitch = 1.48f;
constexpr float kMinDistance = 1.2f;
constexpr float kMaxDistance = 240.0f;
constexpr float kOrbitSensitivity = 0.0075f;
constexpr float kPanSensitivity = 0.0016f;
constexpr float kZoomFactor = 0.88f;
constexpr float kFocusSmoothSpeed = 12.0f;
constexpr float kFocusSnapEpsilonSq = 1e-4f;
constexpr float kMaxDeltaTime = 0.1f;

} // namespace

Camera3D::Camera3D() {
    Reset();
}

void Camera3D::Reset() {
    ResetTo(Vec3(0.0f, 0.0f, 0.0f), 18.0f);
}

void Camera3D::ResetTo(const Vec3& target, float distance) {
    m_target = target;
    m_focusTarget.reset();
    m_yaw = -0.785398f;
    m_pitch = 0.610865f;
    m_distance = std::clamp(distance, kMinDistance, kMaxDistance);
}

void Camera3D::SetOrbitView(const Vec3& target, float yawRad, float pitchRad, float distance) {
    m_target = target;
    m_focusTarget.reset();
    m_yaw = yawRad;
    m_pitch = std::clamp(pitchRad, kMinPitch, kMaxPitch);
    m_distance = std::clamp(distance, kMinDistance, kMaxDistance);
}

void Camera3D::FocusOn(const Vec3& newTarget) {
    const Vec3 delta = newTarget - m_target;
    if (VecLengthSq(delta) <= kFocusSnapEpsilonSq) {
        m_target = newTarget;
        m_focusTarget.reset();
        return;
    }
    m_focusTarget = newTarget;
}

void Camera3D::UpdateFocusTransition(float dt) {
    if (!m_focusTarget) {
        return;
    }
    const Vec3 delta = *m_focusTarget - m_target;
    if (VecLengthSq(delta) <= kFocusSnapEpsilonSq) {
        m_target = *m_focusTarget;
        m_focusTarget.reset();
        return;
    }
    const float alpha = 1.0f - std::exp(-kFocusSmoothSpeed * dt);
    m_target += delta * alpha;
}

void Camera3D::ResetInputAnchor() {
    m_hasPrevMouse = false;
}

void Camera3D::SetViewportSize(int width, int height) {
    if (width > 0 && height > 0) {
        m_viewportWidth = width;
        m_viewportHeight = height;
    }
}

void Camera3D::SyncViewportSize() {
    int dw = 0, dh = 0;
    GpuDevice::GetLogicalSize(dw, dh);
    if (dw > 0 && dh > 0) {
        SetViewportSize(dw, dh);
    }
}

void Camera3D::Update(const EditorInputState& input, bool allowOrbit, bool allowPan, bool allowWheel) {
    SyncViewportSize();
    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_hasLastUpdateTime) {
        dt = std::chrono::duration<float>(now - m_lastUpdateTime).count();
        dt = std::clamp(dt, 0.0f, kMaxDeltaTime);
    }
    m_lastUpdateTime = now;
    m_hasLastUpdateTime = true;

    const int mouseX = input.GetMouseX();
    const int mouseY = input.GetMouseY();

    if (!m_hasPrevMouse) {
        m_prevMouseX = mouseX;
        m_prevMouseY = mouseY;
        m_hasPrevMouse = true;
    }

    const int dx = mouseX - m_prevMouseX;
    const int dy = mouseY - m_prevMouseY;
    m_prevMouseX = mouseX;
    m_prevMouseY = mouseY;

    const float wheel = input.GetMouseWheelDelta();

    if (allowOrbit || allowPan) {
        // Right drag: orbit rotation (yaw inverted horizontally for natural camera feel)
        if (allowOrbit && input.IsRightMouseDown()) {
            m_yaw -= static_cast<float>(dx) * kOrbitSensitivity;
            m_pitch += static_cast<float>(dy) * kOrbitSensitivity;
            m_pitch = std::clamp(m_pitch, kMinPitch, kMaxPitch);
        }

        // Middle drag: pan target along camera right & up axes
        if (allowPan && input.IsMiddleMouseDown()) {
            m_focusTarget.reset();
            const Vec3 pos = GetPosition();
            const Vec3 forward = SafeNormalize(m_target - pos);
            const Vec3 worldUp(0.0f, 1.0f, 0.0f);
            const Vec3 right = SafeNormalize(glm::cross(worldUp, forward), Vec3(1.0f, 0.0f, 0.0f));
            const Vec3 up = SafeNormalize(glm::cross(forward, right), worldUp);

            const float panScale = m_distance * kPanSensitivity;
            m_target += right * (-static_cast<float>(dx) * panScale);
            m_target += up * (static_cast<float>(dy) * panScale);
        }
    }

    // Mouse wheel: zoom
    if (allowWheel && std::fabs(wheel) > 1e-4f) {
        const float scale = std::pow(kZoomFactor, wheel);
        m_distance = std::clamp(m_distance * scale, kMinDistance, kMaxDistance);
    }

    UpdateFocusTransition(dt);
}

Vec3 Camera3D::GetPosition() const {
    const float cosPitch = std::cos(m_pitch);
    const float sinPitch = std::sin(m_pitch);
    const float cosYaw = std::cos(m_yaw);
    const float sinYaw = std::sin(m_yaw);

    const Vec3 offset(
        m_distance * cosPitch * sinYaw,
        m_distance * sinPitch,
        -m_distance * cosPitch * cosYaw);
    return m_target + offset;
}

Mat4 Camera3D::GetViewMatrix() const {
    return glm::lookAtLH(GetPosition(), m_target, Vec3(0.0f, 1.0f, 0.0f));
}

Mat4 Camera3D::GetProjMatrix() const {
    const float aspect = (m_viewportHeight > 0)
        ? (static_cast<float>(m_viewportWidth) / static_cast<float>(m_viewportHeight))
        : (16.0f / 9.0f);
    return glm::perspectiveLH_ZO(kDefaultFovYRad, aspect, kNearZ, kFarZ);
}

Mat4 Camera3D::GetViewProjMatrix() const {
    return GetProjMatrix() * GetViewMatrix();
}

FrustumPlanes Camera3D::GetFrustumPlanes() const {
    return FrustumPlanes::FromViewProj(GetViewProjMatrix());
}

Vec3 Camera3D::ProjectWorldToScreen(const Vec3& worldPos) const {
    const Vec4 clip = GetViewProjMatrix() * Vec4(worldPos, 1.0f);
    if (clip.w <= 1e-6f) {
        return Vec3(-1e6f, -1e6f, -1.0f);
    }
    const float invW = 1.0f / clip.w;
    const float ndcX = clip.x * invW;
    const float ndcY = clip.y * invW;
    const float ndcZ = clip.z * invW;
    const float sx = (ndcX * 0.5f + 0.5f) * static_cast<float>(m_viewportWidth);
    const float sy = (0.5f - ndcY * 0.5f) * static_cast<float>(m_viewportHeight);
    return Vec3(sx, sy, ndcZ);
}

Ray3D Camera3D::ScreenToRay(int screenX, int screenY) const {
    const float w = static_cast<float>((std::max)(1, m_viewportWidth));
    const float h = static_cast<float>((std::max)(1, m_viewportHeight));
    const float ndcX = (static_cast<float>(screenX) / w) * 2.0f - 1.0f;
    const float ndcY = 1.0f - (static_cast<float>(screenY) / h) * 2.0f;

    const Mat4 invVP = glm::inverse(GetViewProjMatrix());
    const Vec4 nearClip = invVP * Vec4(ndcX, ndcY, 0.0f, 1.0f);
    const Vec4 farClip = invVP * Vec4(ndcX, ndcY, 1.0f, 1.0f);
    const Vec3 nearPos = (std::fabs(nearClip.w) > 1e-6f) ? (Vec3(nearClip) / nearClip.w) : GetPosition();
    const Vec3 farPos = (std::fabs(farClip.w) > 1e-6f) ? (Vec3(farClip) / farClip.w) : (nearPos + Vec3(0.0f, 0.0f, 1.0f));
    const Vec3 dir = SafeNormalize(farPos - nearPos, Vec3(0.0f, 0.0f, 1.0f));
    return Ray3D{ nearPos, dir };
}

bool Camera3D::IsAabbVisible(const Vec3& bMin, const Vec3& bMax) const {
    return GetFrustumPlanes().IntersectsAabb(bMin, bMax);
}

} // namespace Core3D
