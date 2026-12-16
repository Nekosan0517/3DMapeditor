#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelTransformGizmo.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Core3D {
namespace ModelTransformGizmo {
namespace Detail {

namespace {

constexpr float kRingHitThresholdPx = 20.0f;

float WrapAnglePi(float angle) {
    while (angle > kPi) { angle -= kTwoPi; }
    while (angle < -kPi) { angle += kTwoPi; }
    return angle;
}

Vec3 RingPoint(const Vec3& center, const Vec3& u, const Vec3& v, float radius, float angle) {
    return center + u * (radius * std::cos(angle)) + v * (radius * std::sin(angle));
}

Vec3 RingTangent(const Vec3& u, const Vec3& v, float angle) {
    return u * (-std::sin(angle)) + v * std::cos(angle);
}

bool ComputeScreenEllipseAngle(
    const Camera3D& camera,
    const Vec3& center, const Vec3& u, const Vec3& v, float radius,
    int mouseX, int mouseY, bool& outIsEdgeOn, float& outAngle) {

    const Vec3 c2 = camera.ProjectWorldToScreen(center);
    const Vec3 u2p = camera.ProjectWorldToScreen(center + u * radius);
    const Vec3 v2p = camera.ProjectWorldToScreen(center + v * radius);
    const float ux = u2p.x - c2.x;
    const float uy = u2p.y - c2.y;
    const float vx = v2p.x - c2.x;
    const float vy = v2p.y - c2.y;
    const float uLen = std::hypot(ux, uy);
    const float vLen = std::hypot(vx, vy);
    const float det = ux * vy - uy * vx;

    if (uLen < 4.0f || vLen < 4.0f || std::fabs(det) / (uLen * vLen) < 0.22f) {
        outIsEdgeOn = true;
        return false;
    }
    outIsEdgeOn = false;

    const float dx = static_cast<float>(mouseX) - c2.x;
    const float dy = static_cast<float>(mouseY) - c2.y;
    const float a = (dx * vy - dy * vx) / det;
    const float b = (-dx * uy + dy * ux) / det;
    if (a * a + b * b < 0.012f) {
        return false;
    }
    outAngle = std::atan2(b, a);
    return true;
}

Mat4 BuildRotationMatrixXYZ(float degX, float degY, float degZ) {
    Mat4 m = Mat4Identity();
    if (degX != 0.0f) { m = Mat4RotateX(degX * kDegToRad) * m; }
    if (degY != 0.0f) { m = Mat4RotateY(degY * kDegToRad) * m; }
    if (degZ != 0.0f) { m = Mat4RotateZ(degZ * kDegToRad) * m; }
    return m;
}

Mat4 BuildSingleAxisRotation(ModelGizmoHandle axis, float rad) {
    switch (axis) {
        case ModelGizmoHandle::AxisX: return Mat4RotateX(rad);
        case ModelGizmoHandle::AxisY: return Mat4RotateY(rad);
        case ModelGizmoHandle::AxisZ: return Mat4RotateZ(rad);
        default: return Mat4Identity();
    }
}

// Decomposes left-handed column-vector matrix Rz(rz) * Ry(ry) * Rx(rx) into degrees.
void DecomposeRotationMatrixXYZ(const Mat4& m, float& outDegX, float& outDegY, float& outDegZ) {
    const float sinY = std::clamp(-m[0][2], -1.0f, 1.0f);
    const float ry = std::asin(sinY);
    float rx = 0.0f;
    float rz = 0.0f;
    if (std::fabs(sinY) < 0.99995f) {
        rx = std::atan2(m[1][2], m[2][2]);
        rz = std::atan2(m[0][1], m[0][0]);
    }
    else {
        rx = std::atan2(-m[2][1], m[1][1]);
        rz = 0.0f;
    }
    outDegX = rx * kRadToDeg;
    outDegY = ry * kRadToDeg;
    outDegZ = rz * kRadToDeg;
}

} // namespace

ModelGizmoHandle HitTestRotate(
    const Camera3D& camera,
    const Vec3& pivot, float radius, int mouseX, int mouseY, float* outHitAngle) {

    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);
    ModelGizmoHandle bestAxis = ModelGizmoHandle::None;
    float bestDistSq = kRingHitThresholdPx * kRingHitThresholdPx;
    float bestDepth = (std::numeric_limits<float>::max)();
    float bestAngle = 0.0f;

    constexpr ModelGizmoHandle kAxes[3] = {
        ModelGizmoHandle::AxisX, ModelGizmoHandle::AxisY, ModelGizmoHandle::AxisZ
    };
    for (ModelGizmoHandle axis : kAxes) {
        Vec3 u{}, v{};
        GetRotateAxisBasis(axis, u, v);
        Vec3 prev = camera.ProjectWorldToScreen(RingPoint(pivot, u, v, radius, 0.0f));
        for (int i = 1; i <= kRingSegments; ++i) {
            const float a0 = (static_cast<float>(i - 1) / static_cast<float>(kRingSegments)) * kTwoPi;
            const float a1 = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
            const Vec3 curr = camera.ProjectWorldToScreen(RingPoint(pivot, u, v, radius, a1));
            if (prev.z >= 0.0f && prev.z <= 1.0f && curr.z >= 0.0f && curr.z <= 1.0f) {
                float segT = 0.0f;
                const float distSq = DistanceSqPointToSegment2D(mx, my, prev.x, prev.y, curr.x, curr.y, segT);
                const float depth = prev.z + (curr.z - prev.z) * segT;
                if (distSq < bestDistSq - 9.0f || (std::fabs(distSq - bestDistSq) <= 9.0f && depth < bestDepth)) {
                    bestDistSq = distSq;
                    bestDepth = depth;
                    bestAxis = axis;
                    bestAngle = a0 + (a1 - a0) * segT;
                }
            }
            prev = curr;
        }
    }
    if (bestAxis != ModelGizmoHandle::None && outHitAngle) {
        *outHitAngle = bestAngle;
    }
    return bestAxis;
}

void BeginRotateDrag(
    ModelTransformGizmoState& state, const Camera3D& camera, ModelGizmoHandle handle,
    const Vec3& pivot, float radius, int mouseX, int mouseY, float hitAngle) {

    state.dragStartRotMatrix = BuildRotationMatrixXYZ(
        state.dragStartTransform.rotDegX,
        state.dragStartTransform.rotDegY,
        state.dragStartTransform.rotDegZ);

    Vec3 u{}, v{};
    GetRotateAxisBasis(handle, u, v);
    bool isEdgeOn = false;
    float ellipseAngle = hitAngle;
    const bool validEllipse = ComputeScreenEllipseAngle(
        camera, pivot, u, v, radius, mouseX, mouseY, isEdgeOn, ellipseAngle);
    if (!isEdgeOn) {
        state.useScreenTangentDrag = false;
        const float startAngle = validEllipse ? ellipseAngle : hitAngle;
        state.dragStartAngle = startAngle;
        state.dragPrevAngle = startAngle;
        return;
    }

    state.useScreenTangentDrag = true;
    state.dragStartAngle = hitAngle;
    state.dragPrevAngle = hitAngle;
    const Vec3 p0 = RingPoint(pivot, u, v, radius, hitAngle);
    const Vec3 tangent = RingTangent(u, v, hitAngle);
    const Vec3 s0 = camera.ProjectWorldToScreen(p0);
    const Vec3 s1 = camera.ProjectWorldToScreen(p0 + tangent * (radius * 0.25f));
    const float tx = s1.x - s0.x;
    const float ty = s1.y - s0.y;
    const float tLen = std::hypot(tx, ty);
    if (tLen > 1e-3f) {
        state.screenTangentX = tx / tLen;
        state.screenTangentY = ty / tLen;
        state.screenPixelsPerQuarterTurn = std::clamp(tLen * 6.0f, 50.0f, 160.0f);
    }
    else {
        state.screenTangentX = 1.0f;
        state.screenTangentY = 0.0f;
        state.screenPixelsPerQuarterTurn = 85.0f;
    }
}

bool UpdateRotateDrag(
    ModelTransformGizmoState& state, const Camera3D& camera, float radius,
    int mouseX, int mouseY, ModelPlacementTransform& outTransform) {

    if (state.useScreenTangentDrag) {
        const float dx = static_cast<float>(mouseX - state.dragStartMouseX);
        const float dy = static_cast<float>(mouseY - state.dragStartMouseY);
        const float projected = dx * state.screenTangentX + dy * state.screenTangentY;
        state.dragAccumulatedRad = (projected / state.screenPixelsPerQuarterTurn) * kHalfPi;
    }
    else {
        Vec3 u{}, v{};
        GetRotateAxisBasis(state.dragHandle, u, v);
        bool isEdgeOn = false;
        float angle = 0.0f;
        if (ComputeScreenEllipseAngle(camera, state.dragStartPivot, u, v, radius, mouseX, mouseY, isEdgeOn, angle)) {
            state.dragAccumulatedRad += WrapAnglePi(angle - state.dragPrevAngle);
            state.dragPrevAngle = angle;
        }
    }

    const Mat4 rotDelta = BuildSingleAxisRotation(state.dragHandle, state.dragAccumulatedRad);
    const Mat4 newRot = rotDelta * state.dragStartRotMatrix;

    ModelPlacementTransform next = state.dragStartTransform;
    DecomposeRotationMatrixXYZ(newRot, next.rotDegX, next.rotDegY, next.rotDegZ);

    // Keep the model's visual center stationary at dragStartPivot while rotating.
    const Vec3 scaledLocalCenter(
        state.dragStartLocalCenter.x * next.scaleX,
        state.dragStartLocalCenter.y * next.scaleY,
        state.dragStartLocalCenter.z * next.scaleZ);
    const Vec3 rotatedCenter = TransformPoint(newRot, scaledLocalCenter);
    next.offsetX = state.dragStartPivot.x - rotatedCenter.x;
    next.offsetY = state.dragStartPivot.y - rotatedCenter.y;
    next.offsetZ = state.dragStartPivot.z - rotatedCenter.z;

    outTransform = ModelPlacement::Sanitize(next);
    return true;
}

} // namespace Detail
} // namespace ModelTransformGizmo
} // namespace Core3D
