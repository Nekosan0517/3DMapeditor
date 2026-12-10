#pragma once

#include "DxLib.h"
#include <chrono>
#include <optional>

namespace Core3D {

struct Ray3D {
    VECTOR origin{ 0.0f, 0.0f, 0.0f };
    VECTOR direction{ 0.0f, 0.0f, 1.0f };
};

// Orbit camera for 3D voxel editing (right-drag orbit, middle-drag pan, wheel zoom).
class Camera3D {
public:
    Camera3D();

    void Reset();
    void ResetTo(const VECTOR& target, float distance);
    void FocusOn(const VECTOR& newTarget);
    void ResetInputAnchor();
    void Update(bool allowOrbit, bool allowPan, bool allowWheel);
    void ApplyToDxLib() const;

    VECTOR GetPosition() const;
    VECTOR GetTarget() const { return m_target; }

    // Generates a 3D world ray from screen coordinates (call after ApplyToDxLib).
    Ray3D ScreenToRay(int screenX, int screenY) const;

private:
    void UpdateFocusTransition(float dt);

    VECTOR m_target{ 0.0f, 0.0f, 0.0f };
    std::optional<VECTOR> m_focusTarget;
    float m_yaw = -0.785398f;   // -45 deg
    float m_pitch = 0.610865f;  // ~35 deg
    float m_distance = 18.0f;

    std::chrono::steady_clock::time_point m_lastUpdateTime{};
    bool m_hasLastUpdateTime = false;

    int m_prevMouseX = 0;
    int m_prevMouseY = 0;
    bool m_hasPrevMouse = false;
};

} // namespace Core3D
