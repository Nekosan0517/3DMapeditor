#pragma once

#include "core3d/Camera3D.h"
#include "core3d/Math3D.h"
#include "core3d/ModelPlacement.h"
#include "core3d/VoxelOrientation.h"
#include <cstdint>

namespace Core3D {

enum class ModelGizmoMode : uint8_t {
    None = 0,
    Translate,
    Rotate
};

enum class ModelGizmoHandle : uint8_t {
    None = 0,
    AxisX,
    AxisY,
    AxisZ,
    PlaneXY,
    PlaneYZ,
    PlaneXZ
};

struct ModelTransformGizmoState {
    ModelGizmoMode mode = ModelGizmoMode::Translate;
    ModelGizmoHandle hoveredHandle = ModelGizmoHandle::None;
    bool isDragging = false;
    ModelGizmoHandle dragHandle = ModelGizmoHandle::None;

    // Snapshot captured at drag start for continuous delta application and cancel/revert.
    ModelPlacementTransform dragStartTransform{};
    Vec3 dragStartPivot{ 0.0f, 0.0f, 0.0f };
    Vec3 dragStartLocalCenter{ 0.0f, 0.0f, 0.0f };
    Mat4 dragStartRotMatrix = Mat4Identity();

    // Translate drag state (continuous, infinite precision).
    bool useScreenAxisFallback = false;
    float dragStartAxisT = 0.0f;
    Vec3 dragStartPlaneHit{ 0.0f, 0.0f, 0.0f };
    Vec3 dragCurrentDelta{ 0.0f, 0.0f, 0.0f };
    int dragStartMouseX = 0;
    int dragStartMouseY = 0;
    float screenAxisDirX = 1.0f;
    float screenAxisDirY = 0.0f;
    float screenWorldPerPx = 0.005f;

    // Rotate drag state (continuous, infinite precision — no 90-deg snapping).
    bool useScreenTangentDrag = false;
    float dragStartAngle = 0.0f;
    float dragPrevAngle = 0.0f;
    float dragAccumulatedRad = 0.0f;
    float screenTangentX = 1.0f;
    float screenTangentY = 0.0f;
    float screenPixelsPerQuarterTurn = 85.0f;

    void CancelDrag() {
        isDragging = false;
        dragHandle = ModelGizmoHandle::None;
        useScreenAxisFallback = false;
        useScreenTangentDrag = false;
        dragCurrentDelta = Vec3(0.0f, 0.0f, 0.0f);
        dragAccumulatedRad = 0.0f;
    }

    void Reset() {
        CancelDrag();
        hoveredHandle = ModelGizmoHandle::None;
    }
};

namespace ModelTransformGizmo {

inline constexpr float kPi = 3.14159265359f;
inline constexpr float kTwoPi = 6.28318530718f;
inline constexpr float kHalfPi = 1.57079632679f;
inline constexpr float kRadToDeg = 180.0f / kPi;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr int kRingSegments = 64;
inline constexpr float kPlanePatchMin = 0.20f;
inline constexpr float kPlanePatchMax = 0.42f;

// Computes an appropriate gizmo radius/arm-length for the model's current transformed bounds.
float ComputeGizmoScale(const Vec3& boundsMin, const Vec3& boundsMax, bool hasBounds);

// Returns unit direction vector for AxisX/AxisY/AxisZ.
Vec3 GetAxisVector(ModelGizmoHandle handle);

// Returns orthonormal (U, V) basis for the rotation plane of AxisX/AxisY/AxisZ (+angle rotates U -> V).
void GetRotateAxisBasis(ModelGizmoHandle handle, Vec3& outU, Vec3& outV);

// Hit-tests the currently active gizmo mode at screen coordinates (mouseX, mouseY).
ModelGizmoHandle HitTest(
    const Camera3D& camera,
    ModelGizmoMode mode,
    const Vec3& pivot,
    float gizmoScale,
    int mouseX,
    int mouseY,
    float* outHitAngle = nullptr);

// Begins a continuous translate or rotate drag.
void BeginDrag(
    ModelTransformGizmoState& state,
    ModelGizmoHandle handle,
    const ModelPlacementTransform& currentTransform,
    const Vec3& pivot,
    const Vec3& srcLocalCenter,
    float gizmoScale,
    const Camera3D& camera,
    int mouseX,
    int mouseY,
    float hitAngle);

// Updates the active drag and writes the updated continuous transform to outTransform.
// Returns true if outTransform was modified.
bool UpdateDrag(
    ModelTransformGizmoState& state,
    float gizmoScale,
    const Camera3D& camera,
    int mouseX,
    int mouseY,
    ModelPlacementTransform& outTransform);

// Draws the active 3D gizmo (translate arrows + plane patches, or continuous rotate rings + arc).
void Draw(
    const Vec3& pivot,
    float gizmoScale,
    const Vec3& cameraPos,
    const ModelTransformGizmoState& state);

// Human-readable handle name (e.g. "X軸", "XY平面").
const char* HandleToDisplayName(ModelGizmoHandle handle);

namespace Detail {
float DistanceSqPointToSegment2D(
    float px, float py, float ax, float ay, float bx, float by, float& outT);
ModelGizmoHandle HitTestRotate(
    const Camera3D& camera,
    const Vec3& pivot, float radius, int mouseX, int mouseY, float* outHitAngle);
void BeginRotateDrag(
    ModelTransformGizmoState& state, const Camera3D& camera, ModelGizmoHandle handle,
    const Vec3& pivot, float radius, int mouseX, int mouseY, float hitAngle);
bool UpdateRotateDrag(
    ModelTransformGizmoState& state, const Camera3D& camera, float radius,
    int mouseX, int mouseY, ModelPlacementTransform& outTransform);
} // namespace Detail

} // namespace ModelTransformGizmo

} // namespace Core3D
