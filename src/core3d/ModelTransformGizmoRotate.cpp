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

VECTOR RingPoint(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, float angle) {
    return VAdd(center, VAdd(VScale(u, radius * std::cos(angle)), VScale(v, radius * std::sin(angle))));
}

VECTOR RingTangent(const VECTOR& u, const VECTOR& v, float angle) {
    return VAdd(VScale(u, -std::sin(angle)), VScale(v, std::cos(angle)));
}

bool ComputeScreenEllipseAngle(
    const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius,
    int mouseX, int mouseY, bool& outIsEdgeOn, float& outAngle) {

    const VECTOR c2 = ConvWorldPosToScreenPos(center);
    const VECTOR u2p = ConvWorldPosToScreenPos(VAdd(center, VScale(u, radius)));
    const VECTOR v2p = ConvWorldPosToScreenPos(VAdd(center, VScale(v, radius)));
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

MATRIX BuildRotationMatrixXYZ(float degX, float degY, float degZ) {
    MATRIX m = MGetIdent();
    if (degX != 0.0f) { m = MMult(m, MGetRotX(degX * kDegToRad)); }
    if (degY != 0.0f) { m = MMult(m, MGetRotY(degY * kDegToRad)); }
    if (degZ != 0.0f) { m = MMult(m, MGetRotZ(degZ * kDegToRad)); }
    return m;
}

MATRIX BuildSingleAxisRotation(ModelGizmoHandle axis, float rad) {
    switch (axis) {
        case ModelGizmoHandle::AxisX: return MGetRotX(rad);
        case ModelGizmoHandle::AxisY: return MGetRotY(rad);
        case ModelGizmoHandle::AxisZ: return MGetRotZ(rad);
        default: return MGetIdent();
    }
}

// Decomposes DxLib left-handed row-vector matrix Rx(rx) * Ry(ry) * Rz(rz) into degrees.
void DecomposeRotationMatrixXYZ(const MATRIX& m, float& outDegX, float& outDegY, float& outDegZ) {
    const float sinY = std::clamp(-m.m[0][2], -1.0f, 1.0f);
    const float ry = std::asin(sinY);
    float rx = 0.0f;
    float rz = 0.0f;
    if (std::fabs(sinY) < 0.99995f) {
        rx = std::atan2(m.m[1][2], m.m[2][2]);
        rz = std::atan2(m.m[0][1], m.m[0][0]);
    }
    else {
        rx = std::atan2(-m.m[2][1], m.m[1][1]);
        rz = 0.0f;
    }
    outDegX = rx * kRadToDeg;
    outDegY = ry * kRadToDeg;
    outDegZ = rz * kRadToDeg;
}

} // namespace

ModelGizmoHandle HitTestRotate(
    const VECTOR& pivot, float radius, int mouseX, int mouseY, float* outHitAngle) {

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
        VECTOR u{}, v{};
        GetRotateAxisBasis(axis, u, v);
        VECTOR prev = ConvWorldPosToScreenPos(RingPoint(pivot, u, v, radius, 0.0f));
        for (int i = 1; i <= kRingSegments; ++i) {
            const float a0 = (static_cast<float>(i - 1) / static_cast<float>(kRingSegments)) * kTwoPi;
            const float a1 = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
            const VECTOR curr = ConvWorldPosToScreenPos(RingPoint(pivot, u, v, radius, a1));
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
    ModelTransformGizmoState& state, ModelGizmoHandle handle,
    const VECTOR& pivot, float radius, int mouseX, int mouseY, float hitAngle) {

    state.dragStartRotMatrix = BuildRotationMatrixXYZ(
        state.dragStartTransform.rotDegX,
        state.dragStartTransform.rotDegY,
        state.dragStartTransform.rotDegZ);

    VECTOR u{}, v{};
    GetRotateAxisBasis(handle, u, v);
    bool isEdgeOn = false;
    float ellipseAngle = hitAngle;
    const bool validEllipse = ComputeScreenEllipseAngle(
        pivot, u, v, radius, mouseX, mouseY, isEdgeOn, ellipseAngle);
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
    const VECTOR p0 = RingPoint(pivot, u, v, radius, hitAngle);
    const VECTOR tangent = RingTangent(u, v, hitAngle);
    const VECTOR s0 = ConvWorldPosToScreenPos(p0);
    const VECTOR s1 = ConvWorldPosToScreenPos(VAdd(p0, VScale(tangent, radius * 0.25f)));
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
    ModelTransformGizmoState& state, float radius,
    int mouseX, int mouseY, ModelPlacementTransform& outTransform) {

    if (state.useScreenTangentDrag) {
        const float dx = static_cast<float>(mouseX - state.dragStartMouseX);
        const float dy = static_cast<float>(mouseY - state.dragStartMouseY);
        const float projected = dx * state.screenTangentX + dy * state.screenTangentY;
        state.dragAccumulatedRad = (projected / state.screenPixelsPerQuarterTurn) * kHalfPi;
    }
    else {
        VECTOR u{}, v{};
        GetRotateAxisBasis(state.dragHandle, u, v);
        bool isEdgeOn = false;
        float angle = 0.0f;
        if (ComputeScreenEllipseAngle(state.dragStartPivot, u, v, radius, mouseX, mouseY, isEdgeOn, angle)) {
            state.dragAccumulatedRad += WrapAnglePi(angle - state.dragPrevAngle);
            state.dragPrevAngle = angle;
        }
    }

    const MATRIX rotDelta = BuildSingleAxisRotation(state.dragHandle, state.dragAccumulatedRad);
    const MATRIX newRot = MMult(state.dragStartRotMatrix, rotDelta);

    ModelPlacementTransform next = state.dragStartTransform;
    DecomposeRotationMatrixXYZ(newRot, next.rotDegX, next.rotDegY, next.rotDegZ);

    // Keep the model's visual center stationary at dragStartPivot while rotating.
    const VECTOR scaledLocalCenter = VGet(
        state.dragStartLocalCenter.x * next.scaleX,
        state.dragStartLocalCenter.y * next.scaleY,
        state.dragStartLocalCenter.z * next.scaleZ);
    const VECTOR rotatedCenter = VTransform(scaledLocalCenter, newRot);
    next.offsetX = state.dragStartPivot.x - rotatedCenter.x;
    next.offsetY = state.dragStartPivot.y - rotatedCenter.y;
    next.offsetZ = state.dragStartPivot.z - rotatedCenter.z;

    outTransform = ModelPlacement::Sanitize(next);
    return true;
}

} // namespace Detail
} // namespace ModelTransformGizmo
} // namespace Core3D

