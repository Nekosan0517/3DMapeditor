#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRotateGizmo.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Core3D {
namespace VoxelRotateGizmo {

namespace {

constexpr float kTwoPi = 6.28318530718f;
constexpr float kHalfPi = 1.57079632679f;
constexpr int kRingSegments = 48;

VECTOR RingPoint(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, float angle) {
    return VAdd(center, VAdd(VScale(u, radius * std::cos(angle)), VScale(v, radius * std::sin(angle))));
}

VECTOR SafeNorm(const VECTOR& v, const VECTOR& fallback) {
    const float len = VSize(v);
    return (len > 1e-5f) ? VScale(v, 1.0f / len) : fallback;
}

VERTEX3D MakeVert(const VECTOR& pos, const COLOR_U8& dif) {
    VERTEX3D v{};
    v.pos = pos;
    v.norm = VGet(0.0f, 1.0f, 0.0f);
    v.dif = dif;
    v.spc = GetColorU8(0, 0, 0, 255);
    return v;
}

void AppendQuad(
    std::vector<VERTEX3D>& verts,
    const VECTOR& a, const VECTOR& b, const VECTOR& c, const VECTOR& d,
    const COLOR_U8& col) {
    verts.push_back(MakeVert(a, col));
    verts.push_back(MakeVert(b, col));
    verts.push_back(MakeVert(c, col));
    verts.push_back(MakeVert(a, col));
    verts.push_back(MakeVert(c, col));
    verts.push_back(MakeVert(d, col));
}

void AppendRibbonSegment(
    std::vector<VERTEX3D>& verts,
    const VECTOR& p0, const VECTOR& p1, const VECTOR& camPos,
    float halfWidth, const COLOR_U8& col) {
    const VECTOR dir = SafeNorm(VSub(p1, p0), VGet(1.0f, 0.0f, 0.0f));
    const VECTOR mid = VScale(VAdd(p0, p1), 0.5f);
    const VECTOR view = SafeNorm(VSub(mid, camPos), VGet(0.0f, 0.0f, 1.0f));
    VECTOR side = VCross(dir, view);
    if (VSize(side) < 1e-4f) {
        side = VCross(dir, VGet(0.0f, 1.0f, 0.0f));
    }
    side = VScale(SafeNorm(side, VGet(1.0f, 0.0f, 0.0f)), halfWidth);
    AppendQuad(verts, VSub(p0, side), VAdd(p0, side), VAdd(p1, side), VSub(p1, side), col);
}

void AppendBillboardDiamond(
    std::vector<VERTEX3D>& verts,
    const VECTOR& pos, const VECTOR& camPos,
    float halfSize, const COLOR_U8& col) {
    const VECTOR fwd = SafeNorm(VSub(pos, camPos), VGet(0.0f, 0.0f, 1.0f));
    VECTOR right = VCross(VGet(0.0f, 1.0f, 0.0f), fwd);
    if (VSize(right) < 1e-4f) {
        right = VCross(VGet(1.0f, 0.0f, 0.0f), fwd);
    }
    right = VScale(SafeNorm(right, VGet(1.0f, 0.0f, 0.0f)), halfSize);
    const VECTOR up = VScale(SafeNorm(VCross(fwd, right), VGet(0.0f, 1.0f, 0.0f)), halfSize);
    AppendQuad(verts, VAdd(pos, up), VAdd(pos, right), VSub(pos, up), VSub(pos, right), col);
}

void FlushTris(const std::vector<VERTEX3D>& verts, int alpha = 255) {
    if (verts.empty()) {
        return;
    }
    if (alpha < 255) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
    }
    DrawPolygon3D(verts.data(), static_cast<int>(verts.size() / 3), DX_NONE_GRAPH, TRUE);
    if (alpha < 255) {
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

COLOR_U8 AxisColorU8(RotateAxis axis, bool emphasized, bool dimmed) {
    if (emphasized) {
        switch (axis) {
            case RotateAxis::X: return GetColorU8(255, 200, 105, 255);
            case RotateAxis::Y: return GetColorU8(180, 255, 130, 255);
            case RotateAxis::Z: return GetColorU8(135, 225, 255, 255);
        }
    }
    if (dimmed) {
        switch (axis) {
            case RotateAxis::X: return GetColorU8(140, 58, 58, 255);
            case RotateAxis::Y: return GetColorU8(58, 135, 78, 255);
            case RotateAxis::Z: return GetColorU8(58, 100, 150, 255);
        }
    }
    switch (axis) {
        case RotateAxis::X: return GetColorU8(245, 78, 78, 255);
        case RotateAxis::Y: return GetColorU8(72, 235, 118, 255);
        case RotateAxis::Z: return GetColorU8(82, 168, 255, 255);
    }
    return GetColorU8(255, 255, 255, 255);
}

void DrawRibbonRing(
    const VECTOR& center, const VECTOR& u, const VECTOR& v, const VECTOR& camPos,
    float radius, float halfWidth, const COLOR_U8& col, int alpha) {
    std::vector<VERTEX3D> verts;
    verts.reserve(static_cast<size_t>(kRingSegments) * 6);

    auto computeSide = [&](const VECTOR& pos, float angle) {
        const VECTOR tangent = VAdd(VScale(u, -std::sin(angle)), VScale(v, std::cos(angle)));
        const VECTOR view = SafeNorm(VSub(pos, camPos), VGet(0.0f, 0.0f, 1.0f));
        VECTOR s = VCross(tangent, view);
        if (VSize(s) < 1e-4f) {
            s = VCross(tangent, VGet(0.0f, 1.0f, 0.0f));
        }
        return VScale(SafeNorm(s, u), halfWidth);
    };

    VECTOR prev = RingPoint(center, u, v, radius, 0.0f);
    VECTOR prevSide = computeSide(prev, 0.0f);
    for (int i = 1; i <= kRingSegments; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
        const VECTOR curr = RingPoint(center, u, v, radius, angle);
        const VECTOR currSide = computeSide(curr, angle);
        AppendQuad(
            verts,
            VSub(prev, prevSide), VAdd(prev, prevSide),
            VAdd(curr, currSide), VSub(curr, currSide),
            col);
        prev = curr;
        prevSide = currSide;
    }
    FlushTris(verts, alpha);
}

void DrawSnapSectorAndGuides(
    const VECTOR& center, const VECTOR& u, const VECTOR& v, const VECTOR& camPos,
    float radius, float worldPerPx, const RotateGizmoState& state) {
    const float baseAngle = state.displayBaseAngle;
    const float snappedDelta = static_cast<float>(state.snappedQuarterSteps) * kHalfPi;
    const float snappedEndAngle = baseAngle + snappedDelta;
    const float liveAngle = state.dragStartAngle + state.dragAccumulatedAngle;

    if (state.snappedQuarterSteps != 0) {
        const float clampedDelta = std::clamp(snappedDelta, -kTwoPi, kTwoPi);
        const int segs = std::clamp(std::abs(state.snappedQuarterSteps) * 14, 1, 56);
        std::vector<VERTEX3D> sectorVerts;
        sectorVerts.reserve(static_cast<size_t>(segs) * 3);
        const COLOR_U8 sectorCol = GetColorU8(255, 232, 90, 255);
        for (int i = 0; i < segs; ++i) {
            const float a0 = baseAngle + clampedDelta * (static_cast<float>(i) / static_cast<float>(segs));
            const float a1 = baseAngle + clampedDelta * (static_cast<float>(i + 1) / static_cast<float>(segs));
            sectorVerts.push_back(MakeVert(center, sectorCol));
            sectorVerts.push_back(MakeVert(RingPoint(center, u, v, radius * 0.96f, a0), sectorCol));
            sectorVerts.push_back(MakeVert(RingPoint(center, u, v, radius * 0.96f, a1), sectorCol));
        }
        FlushTris(sectorVerts, 82);
    }

    std::vector<VERTEX3D> guideVerts;
    guideVerts.reserve(30);
    AppendRibbonSegment(
        guideVerts, center, RingPoint(center, u, v, radius, baseAngle),
        camPos, worldPerPx * 2.2f, GetColorU8(230, 235, 245, 255));
    AppendRibbonSegment(
        guideVerts, center, RingPoint(center, u, v, radius * 1.12f, snappedEndAngle),
        camPos, worldPerPx * 3.4f, GetColorU8(255, 242, 95, 255));
    AppendRibbonSegment(
        guideVerts, center, RingPoint(center, u, v, radius * 0.98f, liveAngle),
        camPos, worldPerPx * 1.5f, GetColorU8(120, 240, 255, 255));
    AppendBillboardDiamond(
        guideVerts, RingPoint(center, u, v, radius, liveAngle),
        camPos, worldPerPx * 5.5f, GetColorU8(120, 240, 255, 255));
    FlushTris(guideVerts, 255);
}

} // namespace

void Draw(const VECTOR& center, float radius, const VECTOR& cameraPos, const RotateGizmoState& state) {
    SetUseLighting(FALSE);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);
    SetUseBackCulling(FALSE);

    const float camDist = std::max(1.0f, VSize(VSub(center, cameraPos)));
    const float worldPerPx = std::clamp(camDist * 0.00165f, 0.003f, radius * 0.09f);

    // Face-piercing center axes (+/- X, Y, Z) so ring alignment with block faces is unmistakable.
    std::vector<VERTEX3D> axisVerts;
    axisVerts.reserve(36);
    const float axisLen = radius * 0.86f;
    AppendRibbonSegment(axisVerts, VAdd(center, VGet(-axisLen, 0, 0)), VAdd(center, VGet(axisLen, 0, 0)),
        cameraPos, worldPerPx * 1.4f, GetColorU8(245, 90, 90, 255));
    AppendRibbonSegment(axisVerts, VAdd(center, VGet(0, -axisLen, 0)), VAdd(center, VGet(0, axisLen, 0)),
        cameraPos, worldPerPx * 1.4f, GetColorU8(85, 240, 125, 255));
    AppendRibbonSegment(axisVerts, VAdd(center, VGet(0, 0, -axisLen)), VAdd(center, VGet(0, 0, axisLen)),
        cameraPos, worldPerPx * 1.4f, GetColorU8(90, 175, 255, 255));
    FlushTris(axisVerts, 115);

    constexpr RotateAxis kAxes[3] = { RotateAxis::X, RotateAxis::Y, RotateAxis::Z };
    for (int pass = 0; pass < 2; ++pass) {
        for (RotateAxis axis : kAxes) {
            const bool isDragged = state.isDragging && (state.dragAxis == axis);
            const bool isHovered = !state.isDragging && state.hoveredAxis && (*state.hoveredAxis == axis);
            const bool emphasized = isDragged || isHovered;
            if ((pass == 0 && emphasized) || (pass == 1 && !emphasized)) {
                continue;
            }
            const bool dimmed = state.isDragging && !isDragged;
            const COLOR_U8 col = AxisColorU8(axis, emphasized, dimmed);
            const float halfW = worldPerPx * (emphasized ? 5.0f : (dimmed ? 2.0f : 3.2f));
            const int alpha = dimmed ? 120 : 255;

            VECTOR u{}, v{}, n{};
            GetAxisBasis(axis, u, v, n);
            DrawRibbonRing(center, u, v, cameraPos, radius, halfW, col, alpha);

            // 90-degree face-piercing knobs (0, 90, 180, 270 deg)
            std::vector<VERTEX3D> knobVerts;
            knobVerts.reserve(48);
            const float knobOuter = worldPerPx * (emphasized ? 8.5f : (dimmed ? 4.0f : 6.2f));
            const float knobInner = knobOuter * 0.62f;
            const COLOR_U8 white = GetColorU8(250, 252, 255, 255);
            for (int q = 0; q < 4; ++q) {
                const VECTOR kp = RingPoint(center, u, v, radius, static_cast<float>(q) * kHalfPi);
                AppendBillboardDiamond(knobVerts, kp, cameraPos, knobOuter, white);
                AppendBillboardDiamond(knobVerts, kp, cameraPos, knobInner, col);
            }
            FlushTris(knobVerts, alpha);
        }
    }

    if (state.isDragging) {
        VECTOR u{}, v{}, n{};
        GetAxisBasis(state.dragAxis, u, v, n);
        DrawSnapSectorAndGuides(center, u, v, cameraPos, radius, worldPerPx, state);
    }

    SetUseBackCulling(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetUseZBuffer3D(TRUE);
    SetUseLighting(TRUE);
}

} // namespace VoxelRotateGizmo
} // namespace Core3D
