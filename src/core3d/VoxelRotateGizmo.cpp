#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRotateGizmo.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Core3D {
namespace VoxelRotateGizmo {

namespace {

constexpr float kPi = 3.14159265359f;
constexpr float kTwoPi = 6.28318530718f;
constexpr float kHalfPi = 1.57079632679f;
constexpr int kRingSegments = 48;
constexpr float kHitThresholdPx = 22.0f;

float WrapAnglePi(float angle) {
    while (angle > kPi) { angle -= kTwoPi; }
    while (angle < -kPi) { angle += kTwoPi; }
    return angle;
}

VECTOR RingPoint(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, float angle) {
    return VAdd(center, VAdd(VScale(u, radius * std::cos(angle)), VScale(v, radius * std::sin(angle))));
}

// Projects mouse into the ring's screen-space affine (U, V) ellipse basis.
// Immune to perspective plane blow-ups and exact at any non-edge-on camera angle.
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
    if (a * a + b * b < 0.015f) {
        return false;
    }
    outAngle = std::atan2(b, a);
    return true;
}

float DistanceSqPointToSegment2D(
    float px, float py, float ax, float ay, float bx, float by, float& outT) {
    const float abx = bx - ax;
    const float aby = by - ay;
    const float lenSq = abx * abx + aby * aby;
    if (lenSq < 1e-6f) {
        outT = 0.0f;
        const float dx = px - ax;
        const float dy = py - ay;
        return dx * dx + dy * dy;
    }
    const float t = std::clamp(((px - ax) * abx + (py - ay) * aby) / lenSq, 0.0f, 1.0f);
    outT = t;
    const float dx = px - (ax + abx * t);
    const float dy = py - (ay + aby * t);
    return dx * dx + dy * dy;
}

} // namespace

void GetAxisBasis(RotateAxis axis, VECTOR& outU, VECTOR& outV, VECTOR& outNormal) {
    switch (axis) {
        case RotateAxis::X:
            outU = VGet(0.0f, 1.0f, 0.0f);
            outV = VGet(0.0f, 0.0f, 1.0f);
            outNormal = VGet(1.0f, 0.0f, 0.0f);
            return;
        case RotateAxis::Y:
            outU = VGet(0.0f, 0.0f, 1.0f);
            outV = VGet(1.0f, 0.0f, 0.0f);
            outNormal = VGet(0.0f, 1.0f, 0.0f);
            return;
        case RotateAxis::Z:
            outU = VGet(1.0f, 0.0f, 0.0f);
            outV = VGet(0.0f, 1.0f, 0.0f);
            outNormal = VGet(0.0f, 0.0f, 1.0f);
            return;
    }
}

float ComputeRadius(const std::optional<VoxelBounds>& bounds, float voxelSize) {
    const float baseRadius = voxelSize * 1.30f;
    if (!bounds) {
        return baseRadius;
    }
    const VoxelCoord sz = bounds->GetSize();
    const float halfDiag = 0.5f * std::sqrt(
        static_cast<float>(sz.x * sz.x + sz.y * sz.y + sz.z * sz.z)) * voxelSize;
    return std::clamp(halfDiag + voxelSize * 0.60f, baseRadius, voxelSize * 10.0f);
}

std::optional<RotateAxis> HitTest(
    const VECTOR& center, float radius, int mouseX, int mouseY, float* outHitAngle) {
    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);
    std::optional<RotateAxis> bestAxis;
    float bestDistSq = kHitThresholdPx * kHitThresholdPx;
    float bestDepth = std::numeric_limits<float>::max();
    float bestAngle = 0.0f;

    constexpr RotateAxis kAxes[3] = { RotateAxis::X, RotateAxis::Y, RotateAxis::Z };
    for (RotateAxis axis : kAxes) {
        VECTOR u{}, v{}, n{};
        GetAxisBasis(axis, u, v, n);
        VECTOR prevScreen = ConvWorldPosToScreenPos(RingPoint(center, u, v, radius, 0.0f));

        for (int i = 1; i <= kRingSegments; ++i) {
            const float a0 = (static_cast<float>(i - 1) / static_cast<float>(kRingSegments)) * kTwoPi;
            const float a1 = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
            const VECTOR currScreen = ConvWorldPosToScreenPos(RingPoint(center, u, v, radius, a1));

            if (prevScreen.z >= 0.0f && prevScreen.z <= 1.0f && currScreen.z >= 0.0f && currScreen.z <= 1.0f) {
                float segT = 0.0f;
                const float distSq = DistanceSqPointToSegment2D(
                    mx, my, prevScreen.x, prevScreen.y, currScreen.x, currScreen.y, segT);
                const float depth = prevScreen.z + (currScreen.z - prevScreen.z) * segT;
                if (distSq < bestDistSq - 9.0f || (std::fabs(distSq - bestDistSq) <= 9.0f && depth < bestDepth)) {
                    bestDistSq = distSq;
                    bestDepth = depth;
                    bestAxis = axis;
                    bestAngle = a0 + (a1 - a0) * segT;
                }
            }
            prevScreen = currScreen;
        }
    }

    if (bestAxis && outHitAngle) {
        *outHitAngle = bestAngle;
    }
    return bestAxis;
}

void BeginDrag(
    RotateGizmoState& state, RotateAxis axis, const VECTOR& center, float radius,
    int mouseX, int mouseY, float hitAngle) {
    state.isDragging = true;
    state.dragAxis = axis;
    state.dragAccumulatedAngle = 0.0f;
    state.snappedQuarterSteps = 0;
    state.dragStartMouseX = mouseX;
    state.dragStartMouseY = mouseY;

    VECTOR u{}, v{}, n{};
    GetAxisBasis(axis, u, v, n);

    bool isEdgeOn = false;
    float ellipseAngle = hitAngle;
    const bool validEllipse = ComputeScreenEllipseAngle(center, u, v, radius, mouseX, mouseY, isEdgeOn, ellipseAngle);
    if (!isEdgeOn) {
        state.useScreenTangentDrag = false;
        const float startAngle = validEllipse ? ellipseAngle : hitAngle;
        state.dragStartAngle = startAngle;
        state.dragPrevAngle = startAngle;
        state.displayBaseAngle = std::round(startAngle / kHalfPi) * kHalfPi;
        return;
    }

    state.useScreenTangentDrag = true;
    state.dragStartAngle = hitAngle;
    state.dragPrevAngle = hitAngle;
    state.displayBaseAngle = std::round(hitAngle / kHalfPi) * kHalfPi;

    const VECTOR p0 = RingPoint(center, u, v, radius, hitAngle);
    const VECTOR tangent = VAdd(VScale(u, -std::sin(hitAngle)), VScale(v, std::cos(hitAngle)));
    const VECTOR s0 = ConvWorldPosToScreenPos(p0);
    const VECTOR s1 = ConvWorldPosToScreenPos(VAdd(p0, VScale(tangent, radius * 0.25f)));
    const float tx = s1.x - s0.x;
    const float ty = s1.y - s0.y;
    const float tLen = std::hypot(tx, ty);
    if (tLen > 1e-3f) {
        state.screenTangentX = tx / tLen;
        state.screenTangentY = ty / tLen;
        state.screenPixelsPerQuarterTurn = std::clamp(tLen * 6.0f, 50.0f, 150.0f);
    }
    else {
        state.screenTangentX = 1.0f;
        state.screenTangentY = 0.0f;
        state.screenPixelsPerQuarterTurn = 85.0f;
    }
}

int UpdateDrag(
    RotateGizmoState& state, const VECTOR& center, float radius, int mouseX, int mouseY) {
    if (!state.isDragging) {
        return 0;
    }

    if (state.useScreenTangentDrag) {
        const float dx = static_cast<float>(mouseX - state.dragStartMouseX);
        const float dy = static_cast<float>(mouseY - state.dragStartMouseY);
        const float projected = dx * state.screenTangentX + dy * state.screenTangentY;
        state.dragAccumulatedAngle = (projected / state.screenPixelsPerQuarterTurn) * kHalfPi;
    }
    else {
        VECTOR u{}, v{}, n{};
        GetAxisBasis(state.dragAxis, u, v, n);
        bool isEdgeOn = false;
        float angle = 0.0f;
        if (ComputeScreenEllipseAngle(center, u, v, radius, mouseX, mouseY, isEdgeOn, angle)) {
            state.dragAccumulatedAngle += WrapAnglePi(angle - state.dragPrevAngle);
            state.dragPrevAngle = angle;
        }
    }

    state.snappedQuarterSteps = static_cast<int>(std::lround(state.dragAccumulatedAngle / kHalfPi));
    return state.snappedQuarterSteps;
}

} // namespace VoxelRotateGizmo
} // namespace Core3D
