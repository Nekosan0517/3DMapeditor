#pragma once

#include "core3d/Camera3D.h"
#include "core3d/Math3D.h"
#include "core3d/VoxelBounds.h"
#include "core3d/VoxelOrientation.h"
#include <cmath>
#include <optional>

namespace Core3D {

struct RotateGizmoState {
    std::optional<RotateAxis> hoveredAxis;
    bool isDragging = false;
    RotateAxis dragAxis = RotateAxis::Y;
    float displayBaseAngle = 0.0f; // Snapped to nearest 90-deg face axis (0/90/180/270)
    float dragStartAngle = 0.0f;   // Exact angle where mouse grabbed the ring
    float dragPrevAngle = 0.0f;
    float dragAccumulatedAngle = 0.0f;
    int snappedQuarterSteps = 0;

    // Fallback screen-space tangent drag when viewing the ring nearly edge-on.
    bool useScreenTangentDrag = false;
    int dragStartMouseX = 0;
    int dragStartMouseY = 0;
    float screenTangentX = 1.0f;
    float screenTangentY = 0.0f;
    float screenPixelsPerQuarterTurn = 85.0f;

    void CancelDrag() {
        isDragging = false;
        displayBaseAngle = 0.0f;
        dragStartAngle = 0.0f;
        dragPrevAngle = 0.0f;
        dragAccumulatedAngle = 0.0f;
        snappedQuarterSteps = 0;
        useScreenTangentDrag = false;
    }

    void Reset() {
        CancelDrag();
        hoveredAxis.reset();
    }
};

namespace VoxelRotateGizmo {

inline constexpr float kPi = 3.14159265359f;
inline constexpr float kTwoPi = 6.28318530718f;
inline constexpr float kHalfPi = 1.57079632679f;
inline constexpr int kRingSegments = 48;

inline Vec3 RingPoint(const Vec3& center, const Vec3& u, const Vec3& v, float radius, float angle) noexcept {
    return center + u * (radius * std::cos(angle)) + v * (radius * std::sin(angle));
}

inline Vec3 RingTangent(const Vec3& u, const Vec3& v, float angle) noexcept {
    return u * (-std::sin(angle)) + v * std::cos(angle);
}

// Returns orthonormal basis (U, V) in the rotation plane such that rotating +90 deg around axis maps U -> V.
void GetAxisBasis(RotateAxis axis, Vec3& outU, Vec3& outV);

// Computes an appropriate ring radius enclosing the target voxel(s).
float ComputeRadius(const std::optional<VoxelBounds>& bounds, float voxelSize);

// Screen-space 2D distance hit-test against all 3 rings and their 90-degree face knobs.
std::optional<RotateAxis> HitTest(
    const Camera3D& camera,
    const Vec3& center,
    float radius,
    int mouseX,
    int mouseY,
    float* outHitAngle = nullptr);

void BeginDrag(
    RotateGizmoState& state,
    const Camera3D& camera,
    RotateAxis axis,
    const Vec3& center,
    float radius,
    int mouseX,
    int mouseY,
    float hitAngle);

// Updates drag state via screen-ellipse inverse transform and returns current 90-degree snapped steps.
int UpdateDrag(
    RotateGizmoState& state,
    const Camera3D& camera,
    const Vec3& center,
    float radius,
    int mouseX,
    int mouseY);

// Draws thick camera-facing 3D ribbon rings, 90-degree face knobs, axis guides, and snapped sector.
void Draw(
    const Vec3& center,
    float radius,
    const Vec3& cameraPos,
    const RotateGizmoState& state);

} // namespace VoxelRotateGizmo
} // namespace Core3D
