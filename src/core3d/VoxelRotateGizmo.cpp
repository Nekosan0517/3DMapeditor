#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRotateGizmo.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace Core3D {
namespace VoxelRotateGizmo {

namespace {

constexpr float kPi = 3.14159265359f;
constexpr float kTwoPi = 6.28318530718f;
constexpr float kHalfPi = 1.57079632679f;
constexpr int kRingSegments = 48;
constexpr float kHitThresholdPx = 15.0f;

float WrapAnglePi(float angle) {
    while (angle > kPi) { angle -= kTwoPi; }
    while (angle < -kPi) { angle += kTwoPi; }
    return angle;
}

VECTOR RingPoint(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, float angle) {
    return VAdd(center, VAdd(VScale(u, radius * std::cos(angle)), VScale(v, radius * std::sin(angle))));
}

bool IntersectRayPlaneAngle(
    const Ray3D& ray, const VECTOR& center,
    const VECTOR& u, const VECTOR& v, const VECTOR& normal, float& outAngle) {
    const float denom = VDot(ray.direction, normal);
    if (std::fabs(denom) < 0.16f) {
        return false;
    }
    const float t = VDot(VSub(center, ray.origin), normal) / denom;
    if (t <= 0.01f) {
        return false;
    }
    const VECTOR rel = VSub(VAdd(ray.origin, VScale(ray.direction, t)), center);
    const float projU = VDot(rel, u);
    const float projV = VDot(rel, v);
    if (projU * projU + projV * projV < 1e-6f) {
        return false;
    }
    outAngle = std::atan2(projV, projU);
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

unsigned int AxisRingColor(RotateAxis axis, bool emphasized, bool dimmed) {
    if (emphasized) {
        switch (axis) {
            case RotateAxis::X: return GetColor(255, 195, 110);
            case RotateAxis::Y: return GetColor(185, 255, 145);
            case RotateAxis::Z: return GetColor(145, 225, 255);
        }
    }
    if (dimmed) {
        switch (axis) {
            case RotateAxis::X: return GetColor(135, 55, 55);
            case RotateAxis::Y: return GetColor(55, 130, 75);
            case RotateAxis::Z: return GetColor(55, 95, 145);
        }
    }
    switch (axis) {
        case RotateAxis::X: return GetColor(245, 80, 80);
        case RotateAxis::Y: return GetColor(80, 235, 120);
        case RotateAxis::Z: return GetColor(85, 165, 255);
    }
    return GetColor(255, 255, 255);
}

void DrawRingLoop(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, unsigned int color) {
    VECTOR prev = RingPoint(center, u, v, radius, 0.0f);
    for (int i = 1; i <= kRingSegments; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
        const VECTOR curr = RingPoint(center, u, v, radius, angle);
        DrawLine3D(prev, curr, color);
        prev = curr;
    }
}

void DrawSnapSector(
    const VECTOR& center, const VECTOR& u, const VECTOR& v,
    float radius, float startAngle, int quarterSteps) {
    DrawLine3D(center, RingPoint(center, u, v, radius, startAngle), GetColor(210, 210, 220));
    const float deltaAngle = static_cast<float>(quarterSteps) * kHalfPi;
    DrawLine3D(center, RingPoint(center, u, v, radius * 1.12f, startAngle + deltaAngle), GetColor(255, 240, 100));
    if (quarterSteps == 0) {
        return;
    }

    const float clampedDelta = std::clamp(deltaAngle, -kTwoPi, kTwoPi);
    const int segs = std::clamp(std::abs(quarterSteps) * 12, 1, 48);
    std::vector<VERTEX3D> verts;
    verts.reserve(static_cast<size_t>(segs) * 6);
    const COLOR_U8 dif = GetColorU8(255, 230, 90, 255);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 255);
    const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);

    auto makeVert = [&](const VECTOR& p) {
        VERTEX3D vert{};
        vert.pos = p;
        vert.norm = norm;
        vert.dif = dif;
        vert.spc = spc;
        return vert;
    };

    for (int i = 0; i < segs; ++i) {
        const float a0 = startAngle + clampedDelta * (static_cast<float>(i) / static_cast<float>(segs));
        const float a1 = startAngle + clampedDelta * (static_cast<float>(i + 1) / static_cast<float>(segs));
        const VECTOR p0 = RingPoint(center, u, v, radius * 0.96f, a0);
        const VECTOR p1 = RingPoint(center, u, v, radius * 0.96f, a1);
        verts.push_back(makeVert(center));
        verts.push_back(makeVert(p0));
        verts.push_back(makeVert(p1));
        verts.push_back(makeVert(center));
        verts.push_back(makeVert(p1));
        verts.push_back(makeVert(p0));
    }

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 72);
    DrawPolygon3D(verts.data(), static_cast<int>(verts.size() / 3), DX_NONE_GRAPH, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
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
    const float baseRadius = voxelSize * 1.25f;
    if (!bounds) {
        return baseRadius;
    }
    const VoxelCoord sz = bounds->GetSize();
    const float halfDiag = 0.5f * std::sqrt(
        static_cast<float>(sz.x * sz.x + sz.y * sz.y + sz.z * sz.z)) * voxelSize;
    return std::clamp(halfDiag + voxelSize * 0.55f, baseRadius, voxelSize * 10.0f);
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
                if (distSq < bestDistSq - 4.0f || (std::fabs(distSq - bestDistSq) <= 4.0f && depth < bestDepth)) {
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
    const Ray3D& ray, int mouseX, int mouseY, float hitAngle) {
    state.isDragging = true;
    state.dragAxis = axis;
    state.dragAccumulatedAngle = 0.0f;
    state.snappedQuarterSteps = 0;
    state.dragStartMouseX = mouseX;
    state.dragStartMouseY = mouseY;

    VECTOR u{}, v{}, n{};
    GetAxisBasis(axis, u, v, n);

    float planeAngle = 0.0f;
    if (IntersectRayPlaneAngle(ray, center, u, v, n, planeAngle)) {
        state.useScreenTangentDrag = false;
        state.dragStartAngle = planeAngle;
        state.dragPrevAngle = planeAngle;
        return;
    }

    state.useScreenTangentDrag = true;
    state.dragStartAngle = hitAngle;
    state.dragPrevAngle = hitAngle;

    const VECTOR p0 = RingPoint(center, u, v, radius, hitAngle);
    const VECTOR tangent = VAdd(VScale(u, -std::sin(hitAngle)), VScale(v, std::cos(hitAngle)));
    const VECTOR s0 = ConvWorldPosToScreenPos(p0);
    const VECTOR s1 = ConvWorldPosToScreenPos(VAdd(p0, VScale(tangent, radius * 0.25f)));
    const float tx = s1.x - s0.x;
    const float ty = s1.y - s0.y;
    const float tLen = std::sqrt(tx * tx + ty * ty);
    if (tLen > 1e-3f) {
        state.screenTangentX = tx / tLen;
        state.screenTangentY = ty / tLen;
        state.screenPixelsPerQuarterTurn = std::clamp(tLen * 6.0f, 45.0f, 140.0f);
    }
    else {
        state.screenTangentX = 1.0f;
        state.screenTangentY = 0.0f;
        state.screenPixelsPerQuarterTurn = 85.0f;
    }
}

int UpdateDrag(
    RotateGizmoState& state, const VECTOR& center, float radius,
    const Ray3D& ray, int mouseX, int mouseY) {
    if (!state.isDragging) {
        return 0;
    }
    (void)radius;

    if (state.useScreenTangentDrag) {
        const float dx = static_cast<float>(mouseX - state.dragStartMouseX);
        const float dy = static_cast<float>(mouseY - state.dragStartMouseY);
        const float projected = dx * state.screenTangentX + dy * state.screenTangentY;
        state.dragAccumulatedAngle = (projected / state.screenPixelsPerQuarterTurn) * kHalfPi;
    }
    else {
        VECTOR u{}, v{}, n{};
        GetAxisBasis(state.dragAxis, u, v, n);
        float angle = 0.0f;
        if (IntersectRayPlaneAngle(ray, center, u, v, n, angle)) {
            state.dragAccumulatedAngle += WrapAnglePi(angle - state.dragPrevAngle);
            state.dragPrevAngle = angle;
        }
    }

    state.snappedQuarterSteps = static_cast<int>(std::lround(state.dragAccumulatedAngle / kHalfPi));
    return state.snappedQuarterSteps;
}

void Draw(const VECTOR& center, float radius, const RotateGizmoState& state) {
    SetUseLighting(FALSE);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);

    constexpr RotateAxis kAxes[3] = { RotateAxis::X, RotateAxis::Y, RotateAxis::Z };
    const unsigned int tickColor = GetColor(245, 245, 255);

    for (int pass = 0; pass < 2; ++pass) {
        for (RotateAxis axis : kAxes) {
            const bool isDragged = state.isDragging && (state.dragAxis == axis);
            const bool isHovered = !state.isDragging && state.hoveredAxis && (*state.hoveredAxis == axis);
            const bool emphasized = isDragged || isHovered;
            if ((pass == 0 && emphasized) || (pass == 1 && !emphasized)) {
                continue;
            }
            const bool dimmed = state.isDragging && !isDragged;
            const unsigned int col = AxisRingColor(axis, emphasized, dimmed);

            VECTOR u{}, v{}, n{};
            GetAxisBasis(axis, u, v, n);
            DrawRingLoop(center, u, v, radius, col);
            if (emphasized) {
                DrawRingLoop(center, u, v, radius * 0.975f, col);
                DrawRingLoop(center, u, v, radius * 1.025f, col);
            }

            const float tickInner = radius * (emphasized ? 0.90f : 0.94f);
            const float tickOuter = radius * (emphasized ? 1.12f : 1.07f);
            const unsigned int tCol = dimmed ? col : tickColor;
            for (int q = 0; q < 4; ++q) {
                const float angle = static_cast<float>(q) * kHalfPi;
                DrawLine3D(RingPoint(center, u, v, tickInner, angle), RingPoint(center, u, v, tickOuter, angle), tCol);
            }
        }
    }

    if (state.isDragging) {
        VECTOR u{}, v{}, n{};
        GetAxisBasis(state.dragAxis, u, v, n);
        DrawSnapSector(center, u, v, radius, state.dragStartAngle, state.snappedQuarterSteps);
    }

    const float crossLen = radius * 0.12f;
    DrawLine3D(VAdd(center, VGet(-crossLen, 0.0f, 0.0f)), VAdd(center, VGet(crossLen, 0.0f, 0.0f)), GetColor(255, 110, 110));
    DrawLine3D(VAdd(center, VGet(0.0f, -crossLen, 0.0f)), VAdd(center, VGet(0.0f, crossLen, 0.0f)), GetColor(110, 255, 140));
    DrawLine3D(VAdd(center, VGet(0.0f, 0.0f, -crossLen)), VAdd(center, VGet(0.0f, 0.0f, crossLen)), GetColor(110, 190, 255));

    SetWriteZBuffer3D(TRUE);
    SetUseZBuffer3D(TRUE);
    SetUseLighting(TRUE);
}

} // namespace VoxelRotateGizmo
} // namespace Core3D
