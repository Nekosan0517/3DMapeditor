#pragma once

#include "DxLib.h"
#include "core3d/Camera3D.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelSelection.h"
#include <optional>

namespace Core3D {

struct RotateGizmoState {
    bool overlayActive = false;
    bool isPlacementTarget = false;
    VoxelCoord placementAnchor{ 0, 0, 0 };

    std::optional<RotateAxis> hoveredAxis;
    bool isDragging = false;
    RotateAxis dragAxis = RotateAxis::Y;
    float dragStartAngle = 0.0f;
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
        dragStartAngle = 0.0f;
        dragPrevAngle = 0.0f;
        dragAccumulatedAngle = 0.0f;
        snappedQuarterSteps = 0;
        useScreenTangentDrag = false;
    }

    void Close() {
        CancelDrag();
        overlayActive = false;
        isPlacementTarget = false;
        hoveredAxis.reset();
    }
};

namespace VoxelRotateGizmo {

// Returns orthonormal basis (U, V, Normal) such that rotating +90 deg around Normal maps U -> V.
void GetAxisBasis(RotateAxis axis, VECTOR& outU, VECTOR& outV, VECTOR& outNormal);

// Computes an appropriate ring radius enclosing the target voxel(s).
float ComputeRadius(const std::optional<VoxelBounds>& bounds, float voxelSize);

// Screen-space 2D distance hit-test against all 3 rings (reliable even at edge-on camera angles).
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
    const Ray3D& ray,
    int mouseX,
    int mouseY,
    float hitAngle);

// Updates drag state and returns current 90-degree snapped step count.
int UpdateDrag(
    RotateGizmoState& state,
    const VECTOR& center,
    float radius,
    const Ray3D& ray,
    int mouseX,
    int mouseY);

// Draws the 3-axis 90-degree rotation gizmo rings, tick marks, hover highlight, and drag sector.
void Draw(const VECTOR& center, float radius, const RotateGizmoState& state);

} // namespace VoxelRotateGizmo
} // namespace Core3D
