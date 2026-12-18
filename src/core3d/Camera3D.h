#pragma once

#include "core3d/EditorInputState.h"
#include "core3d/Math3D.h"
#include <chrono>
#include <optional>

namespace Core3D {

struct Ray3D {
    Vec3 origin{ 0.0f, 0.0f, 0.0f };
    Vec3 direction{ 0.0f, 0.0f, 1.0f };
};

// Orbit camera for 3D voxel editing (right-drag orbit, middle-drag pan, wheel zoom).
class Camera3D {
public:
    static constexpr float kNearZ = 0.1f;
    static constexpr float kFarZ = 500.0f;
    static constexpr float kDefaultFovYRad = 1.0471975512f; // 60 degrees (matches DxLib default)

    Camera3D();

    void Reset();
    void ResetTo(const Vec3& target, float distance);
    void SetOrbitView(const Vec3& target, float yawRad, float pitchRad, float distance);
    void FocusOn(const Vec3& newTarget);
    void ResetInputAnchor();
    void SetViewportSize(int width, int height);
    void SyncViewportSize();
    void Update(const EditorInputState& input, bool allowOrbit, bool allowPan, bool allowWheel);

    Vec3 GetPosition() const;
    Vec3 GetTarget() const { return m_target; }
    int GetViewportWidth() const { return m_viewportWidth; }
    int GetViewportHeight() const { return m_viewportHeight; }

    Mat4 GetViewMatrix() const;
    Mat4 GetProjMatrix() const;
    Mat4 GetViewProjMatrix() const;
    FrustumPlanes GetFrustumPlanes() const;

    // Projects a 3D world point to logical screen coordinates (x, y in pixels, z in [0, 1] inside clip).
    Vec3 ProjectWorldToScreen(const Vec3& worldPos) const;

    // Generates a 3D world ray from logical screen coordinates.
    Ray3D ScreenToRay(int screenX, int screenY) const;

    bool IsAabbVisible(const Vec3& bMin, const Vec3& bMax) const;

private:
    void UpdateFocusTransition(float dt);

    Vec3 m_target{ 0.0f, 0.0f, 0.0f };
    std::optional<Vec3> m_focusTarget;
    float m_yaw = -0.785398f;   // -45 deg
    float m_pitch = 0.610865f;  // ~35 deg
    float m_distance = 18.0f;
    int m_viewportWidth = 1280;
    int m_viewportHeight = 720;

    std::chrono::steady_clock::time_point m_lastUpdateTime{};
    bool m_hasLastUpdateTime = false;

    int m_prevMouseX = 0;
    int m_prevMouseY = 0;
    bool m_hasPrevMouse = false;
};

} // namespace Core3D
