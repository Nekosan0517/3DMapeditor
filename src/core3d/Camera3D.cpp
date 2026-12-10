#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/Camera3D.h"

#include <algorithm>
#include <cmath>

namespace Core3D {

namespace {
constexpr float kMinPitch = -1.48f;
constexpr float kMaxPitch =  1.48f;
constexpr float kMinDistance = 2.0f;
constexpr float kMaxDistance = 120.0f;
constexpr float kOrbitSensitivity = 0.0065f;
constexpr float kPanSensitivity = 0.0018f;
constexpr float kZoomFactor = 0.88f;
constexpr float kFocusSmoothSpeed = 16.0f;
constexpr float kFocusSnapEpsilon = 0.005f;
constexpr float kMaxDeltaTime = 0.1f;
} // namespace

Camera3D::Camera3D() {
    Reset();
}

void Camera3D::Reset() {
    ResetTo(VGet(0.0f, 0.0f, 0.0f), 18.0f);
}

void Camera3D::ResetTo(const VECTOR& target, float distance) {
    m_target = target;
    m_focusTarget.reset();
    m_yaw = -0.785398f;
    m_pitch = 0.610865f;
    m_distance = distance;
}

void Camera3D::FocusOn(const VECTOR& newTarget) {
    VECTOR diff = VSub(newTarget, m_target);
    if (VSize(diff) <= kFocusSnapEpsilon) {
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

    VECTOR diff = VSub(*m_focusTarget, m_target);
    if (VSize(diff) <= kFocusSnapEpsilon) {
        m_target = *m_focusTarget;
        m_focusTarget.reset();
        return;
    }

    const float alpha = 1.0f - std::exp(-kFocusSmoothSpeed * dt);
    m_target = VAdd(m_target, VScale(diff, alpha));
}

void Camera3D::ResetInputAnchor() {
    m_hasPrevMouse = false;
}

void Camera3D::Update(bool allowOrbit, bool allowPan, bool allowWheel) {
    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_hasLastUpdateTime) {
        dt = std::chrono::duration<float>(now - m_lastUpdateTime).count();
        dt = std::clamp(dt, 0.0f, kMaxDeltaTime);
    }
    m_lastUpdateTime = now;
    m_hasLastUpdateTime = true;

    int mouseX = 0;
    int mouseY = 0;
    GetMousePoint(&mouseX, &mouseY);

    if (!m_hasPrevMouse) {
        m_prevMouseX = mouseX;
        m_prevMouseY = mouseY;
        m_hasPrevMouse = true;
    }

    const int dx = mouseX - m_prevMouseX;
    const int dy = mouseY - m_prevMouseY;
    m_prevMouseX = mouseX;
    m_prevMouseY = mouseY;

    // Always consume wheel delta so scrolling over UI never leaks into the viewport later.
    const int wheel = GetMouseWheelRotVol();

    if (allowOrbit || allowPan) {
        const int mouseButtons = GetMouseInput();

        // Right drag: orbit rotation (yaw inverted horizontally for natural camera feel)
        if (allowOrbit && (mouseButtons & MOUSE_INPUT_RIGHT) != 0) {
            m_yaw -= static_cast<float>(dx) * kOrbitSensitivity;
            m_pitch += static_cast<float>(dy) * kOrbitSensitivity;
            m_pitch = std::clamp(m_pitch, kMinPitch, kMaxPitch);
        }

        // Middle drag: pan target along camera right & up axes
        if (allowPan && (mouseButtons & MOUSE_INPUT_MIDDLE) != 0) {
            m_focusTarget.reset();
            VECTOR pos = GetPosition();
            VECTOR forward = VNorm(VSub(m_target, pos));
            VECTOR worldUp = VGet(0.0f, 1.0f, 0.0f);
            VECTOR right = VNorm(VCross(worldUp, forward));
            VECTOR up = VNorm(VCross(forward, right));

            float panScale = m_distance * kPanSensitivity;
            m_target = VAdd(m_target, VScale(right, -static_cast<float>(dx) * panScale));
            m_target = VAdd(m_target, VScale(up, static_cast<float>(dy) * panScale));
        }
    }

    // Mouse wheel: zoom
    if (allowWheel && wheel != 0) {
        const float scale = std::pow(kZoomFactor, static_cast<float>(wheel));
        m_distance = std::clamp(m_distance * scale, kMinDistance, kMaxDistance);
    }

    UpdateFocusTransition(dt);
}

VECTOR Camera3D::GetPosition() const {
    float cosPitch = std::cos(m_pitch);
    float sinPitch = std::sin(m_pitch);
    float cosYaw = std::cos(m_yaw);
    float sinYaw = std::sin(m_yaw);

    VECTOR offset = VGet(
        m_distance * cosPitch * sinYaw,
        m_distance * sinPitch,
        -m_distance * cosPitch * cosYaw);
    return VAdd(m_target, offset);
}

void Camera3D::ApplyToDxLib() const {
    SetCameraNearFar(0.1f, 500.0f);
    SetCameraPositionAndTarget_UpVecY(GetPosition(), m_target);
}

Ray3D Camera3D::ScreenToRay(int screenX, int screenY) const {
    VECTOR nearPos = ConvScreenPosToWorldPos(VGet(static_cast<float>(screenX), static_cast<float>(screenY), 0.0f));
    VECTOR farPos  = ConvScreenPosToWorldPos(VGet(static_cast<float>(screenX), static_cast<float>(screenY), 1.0f));
    VECTOR dir = VSub(farPos, nearPos);
    float len = VSize(dir);
    if (len > 1e-6f) {
        dir = VScale(dir, 1.0f / len);
    }
    else {
        dir = VGet(0.0f, 0.0f, 1.0f);
    }
    return Ray3D{ nearPos, dir };
}

} // namespace Core3D
