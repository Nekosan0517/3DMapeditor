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

constexpr float kHitThresholdPx = 22.0f;

float WrapAnglePi(float angle) {
    while (angle > kPi) { angle -= kTwoPi; }
    while (angle < -kPi) { angle += kTwoPi; }
    return angle;
}

// Projects mouse into the ring's screen-space affine (U, V) ellipse basis.
// Immune to perspective plane blow-ups and exact at any non-edge-on camera angle.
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

void GetAxisBasis(RotateAxis axis, Vec3& outU, Vec3& outV) {
    switch (axis) {
        case RotateAxis::X:
            outU = Vec3(0.0f, 1.0f, 0.0f);
            outV = Vec3(0.0f, 0.0f, 1.0f);
            return;
        case RotateAxis::Y:
            outU = Vec3(0.0f, 0.0f, 1.0f);
            outV = Vec3(1.0f, 0.0f, 0.0f);
            return;
        case RotateAxis::Z:
            outU = Vec3(1.0f, 0.0f, 0.0f);
            outV = Vec3(0.0f, 1.0f, 0.0f);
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
    const Camera3D& camera,
    const Vec3& center, float radius, int mouseX, int mouseY, float* outHitAngle) {

    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);
    std::optional<RotateAxis> bestAxis;
    float bestDistSq = kHitThresholdPx * kHitThresholdPx;
    float bestDepth = (std::numeric_limits<float>::max)();
    float bestAngle = 0.0f;

    constexpr RotateAxis kAxes[3] = { RotateAxis::X, RotateAxis::Y, RotateAxis::Z };
    for (RotateAxis axis : kAxes) {
        Vec3 u{}, v{};
        GetAxisBasis(axis, u, v);
        Vec3 prevScreen = camera.ProjectWorldToScreen(RingPoint(center, u, v, radius, 0.0f));

        for (int i = 1; i <= kRingSegments; ++i) {
            const float a0 = (static_cast<float>(i - 1) / static_cast<float>(kRingSegments)) * kTwoPi;
            const float a1 = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
            const Vec3 currScreen = camera.ProjectWorldToScreen(RingPoint(center, u, v, radius, a1));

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
    RotateGizmoState& state, const Camera3D& camera, RotateAxis axis, const Vec3& center, float radius,
    int mouseX, int mouseY, float hitAngle) {

    state.isDragging = true;
    state.dragAxis = axis;
    state.dragAccumulatedAngle = 0.0f;
    state.snappedQuarterSteps = 0;
    state.dragStartMouseX = mouseX;
    state.dragStartMouseY = mouseY;

    Vec3 u{}, v{};
    GetAxisBasis(axis, u, v);

    bool isEdgeOn = false;
    float ellipseAngle = hitAngle;
    const bool validEllipse = ComputeScreenEllipseAngle(
        camera, center, u, v, radius, mouseX, mouseY, isEdgeOn, ellipseAngle);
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

    const Vec3 p0 = RingPoint(center, u, v, radius, hitAngle);
    const Vec3 tangent = RingTangent(u, v, hitAngle);
    const Vec3 s0 = camera.ProjectWorldToScreen(p0);
    const Vec3 s1 = camera.ProjectWorldToScreen(p0 + tangent * (radius * 0.25f));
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
    RotateGizmoState& state, const Camera3D& camera, const Vec3& center, float radius, int mouseX, int mouseY) {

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
        Vec3 u{}, v{};
        GetAxisBasis(state.dragAxis, u, v);
        bool isEdgeOn = false;
        float angle = 0.0f;
        if (ComputeScreenEllipseAngle(camera, center, u, v, radius, mouseX, mouseY, isEdgeOn, angle)) {
            state.dragAccumulatedAngle += WrapAnglePi(angle - state.dragPrevAngle);
            state.dragPrevAngle = angle;
        }
    }

    state.snappedQuarterSteps = static_cast<int>(std::lround(state.dragAccumulatedAngle / kHalfPi));
    return state.snappedQuarterSteps;
}

} // namespace VoxelRotateGizmo
} // namespace Core3D
