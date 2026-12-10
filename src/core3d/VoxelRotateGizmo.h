#pragma once

#include "DxLib.h"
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

inline VECTOR RingPoint(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, float angle) {
    return VAdd(center, VAdd(VScale(u, radius * std::cos(angle)), VScale(v, radius * std::sin(angle))));
}

inline VECTOR RingTangent(const VECTOR& u, const VECTOR& v, float angle) {
    return VAdd(VScale(u, -std::sin(angle)), VScale(v, std::cos(angle)));
}

// Returns orthonormal basis (U, V) in the rotation plane such that rotating +90 deg around axis maps U -> V.
void GetAxisBasis(RotateAxis axis, VECTOR& outU, VECTOR& outV);

// Computes an appropriate ring radius enclosing the target voxel(s).
float ComputeRadius(const std::optional<VoxelBounds>& bounds, float voxelSize);

// Screen-space 2D distance hit-test against all 3 rings and their 90-degree face knobs.
std::optional<RotateAxis> HitTest(
    const VECTOR& center,
    float radius,
    int mouseX,
    int mouseY,
    float* outHitAngle = nullptr);

void BeginDrag(
    RotateGizmoState& state,
    RotateAxis axis,
    const VECTOR& center,
    float radius,
    int mouseX,
    int mouseY,
    float hitAngle);

// Updates drag state via screen-ellipse inverse transform and returns current 90-degree snapped steps.
int UpdateDrag(
    RotateGizmoState& state,
    const VECTOR& center,
    float radius,
    int mouseX,
    int mouseY);

// Draws thick camera-facing 3D ribbon rings, 90-degree face knobs, axis guides, and snapped sector.
void Draw(
    const VECTOR& center,
    float radius,
    const VECTOR& cameraPos,
    const RotateGizmoState& state);

} // namespace VoxelRotateGizmo
} // namespace Core3D
