#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRotateGizmo.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelRenderer3D.h"
#include <algorithm>
#include <cmath>

namespace Core3D {
namespace VoxelRotateGizmo {

namespace {

VECTOR SafeNorm(const VECTOR& v, const VECTOR& fallback) {
    const float len = VSize(v);
    return (len > 1e-5f) ? VScale(v, 1.0f / len) : fallback;
}

VECTOR ComputeBillboardSide(
    const VECTOR& pos, const VECTOR& dir, const VECTOR& camPos,
    float halfWidth, const VECTOR& fallback) {

    const VECTOR view = SafeNorm(VSub(pos, camPos), VGet(0.0f, 0.0f, 1.0f));
    VECTOR side = VCross(dir, view);
    if (VSize(side) < 1e-4f) side = VCross(dir, VGet(0.0f, 1.0f, 0.0f));
    return VScale(SafeNorm(side, fallback), halfWidth);
}

void AppendRibbonSegment(
    DynamicMeshBatch& batch,
    const VECTOR& p0, const VECTOR& p1, const VECTOR& camPos,
    float halfWidth, const COLOR_U8& col) {

    const VECTOR dir = SafeNorm(VSub(p1, p0), VGet(1.0f, 0.0f, 0.0f));
    const VECTOR mid = VScale(VAdd(p0, p1), 0.5f);
    const VECTOR side = ComputeBillboardSide(mid, dir, camPos, halfWidth, VGet(1.0f, 0.0f, 0.0f));
    batch.AppendQuad(VSub(p0, side), VAdd(p0, side), VAdd(p1, side), VSub(p1, side), col);
}

void AppendBillboardDiamond(
    DynamicMeshBatch& batch,
    const VECTOR& pos, const VECTOR& camPos,
    float halfSize, const COLOR_U8& col) {

    const VECTOR fwd = SafeNorm(VSub(pos, camPos), VGet(0.0f, 0.0f, 1.0f));
    VECTOR right = VCross(VGet(0.0f, 1.0f, 0.0f), fwd);
    if (VSize(right) < 1e-4f) right = VCross(VGet(1.0f, 0.0f, 0.0f), fwd);
    right = VScale(SafeNorm(right, VGet(1.0f, 0.0f, 0.0f)), halfSize);
    const VECTOR up = VScale(SafeNorm(VCross(fwd, right), VGet(0.0f, 1.0f, 0.0f)), halfSize);
    batch.AppendQuad(VAdd(pos, up), VAdd(pos, right), VSub(pos, up), VSub(pos, right), col);
}

COLOR_U8 AxisColorU8(RotateAxis axis, bool emphasized, bool dimmed) {
    // [state: 0=normal, 1=emphasized, 2=dimmed][axis: X, Y, Z][r, g, b]
    static constexpr uint8_t kPalette[3][3][3] = {
        { { 245,  78,  78 }, {  72, 235, 118 }, {  82, 168, 255 } },
        { { 255, 200, 105 }, { 180, 255, 130 }, { 135, 225, 255 } },
        { { 140,  58,  58 }, {  58, 135,  78 }, {  58, 100, 150 } },
    };
    const int stateIdx = emphasized ? 1 : (dimmed ? 2 : 0);
    const int axisIdx = static_cast<int>(axis);
    if (axisIdx < 0 || axisIdx > 2) return GetColorU8(255, 255, 255, 255);
    const auto& rgb = kPalette[stateIdx][axisIdx];
    return GetColorU8(rgb[0], rgb[1], rgb[2], 255);
}

void DrawRibbonRing(
    DynamicMeshBatch& batch,
    const VECTOR& center, const VECTOR& u, const VECTOR& v, const VECTOR& camPos,
    float radius, float halfWidth, const COLOR_U8& col, int alpha) {

    batch.Clear();
    batch.Reserve(static_cast<size_t>(kRingSegments) * 6);

    VECTOR prev = RingPoint(center, u, v, radius, 0.0f);
    VECTOR prevSide = ComputeBillboardSide(prev, RingTangent(u, v, 0.0f), camPos, halfWidth, u);
    for (int i = 1; i <= kRingSegments; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
        const VECTOR curr = RingPoint(center, u, v, radius, angle);
        const VECTOR currSide = ComputeBillboardSide(curr, RingTangent(u, v, angle), camPos, halfWidth, u);
        batch.AppendQuad(VSub(prev, prevSide), VAdd(prev, prevSide), VAdd(curr, currSide), VSub(curr, currSide), col);
        prev = curr;
        prevSide = currSide;
    }
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, alpha);
}

void DrawSnapSectorAndGuides(
    DynamicMeshBatch& batch,
    const VECTOR& center, const VECTOR& u, const VECTOR& v, const VECTOR& camPos,
    float radius, float worldPerPx, const RotateGizmoState& state) {

    const float baseAngle = state.displayBaseAngle;
    const float snappedDelta = static_cast<float>(state.snappedQuarterSteps) * kHalfPi;
    const float snappedEndAngle = baseAngle + snappedDelta;
    const float liveAngle = state.dragStartAngle + state.dragAccumulatedAngle;

    if (state.snappedQuarterSteps != 0) {
        const float clampedDelta = std::clamp(snappedDelta, -kTwoPi, kTwoPi);
        const int segs = std::clamp(std::abs(state.snappedQuarterSteps) * 14, 1, 56);
        batch.Clear();
        batch.Reserve(static_cast<size_t>(segs) * 3);
        const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);
        const COLOR_U8 sectorCol = GetColorU8(255, 232, 90, 255);
        for (int i = 0; i < segs; ++i) {
            const float a0 = baseAngle + clampedDelta * (static_cast<float>(i) / static_cast<float>(segs));
            const float a1 = baseAngle + clampedDelta * (static_cast<float>(i + 1) / static_cast<float>(segs));
            batch.AppendTriangle(
                MakeVertex3D(center, norm, sectorCol),
                MakeVertex3D(RingPoint(center, u, v, radius * 0.96f, a0), norm, sectorCol),
                MakeVertex3D(RingPoint(center, u, v, radius * 0.96f, a1), norm, sectorCol));
        }
        batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 82);
    }

    batch.Clear();
    batch.Reserve(30);
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius, baseAngle),
        camPos, worldPerPx * 2.2f, GetColorU8(230, 235, 245, 255));
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius * 1.12f, snappedEndAngle),
        camPos, worldPerPx * 3.4f, GetColorU8(255, 242, 95, 255));
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius * 0.98f, liveAngle),
        camPos, worldPerPx * 1.5f, GetColorU8(120, 240, 255, 255));
    AppendBillboardDiamond(batch, RingPoint(center, u, v, radius, liveAngle),
        camPos, worldPerPx * 5.5f, GetColorU8(120, 240, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 255);
}

} // namespace

void Draw(const VECTOR& center, float radius, const VECTOR& cameraPos, const RotateGizmoState& state) {
    ScopedLighting noLight(false);
    ScopedZBuffer noZTest(false);
    ScopedZWrite noZWrite(false);
    ScopedBackCulling noCull(false);

    DynamicMeshBatch& batch = VoxelRenderer3D::GetScratchBatch();
    const float camDist = (std::max)(1.0f, VSize(VSub(center, cameraPos)));
    const float worldPerPx = std::clamp(camDist * 0.00165f, 0.003f, radius * 0.09f);

    // Face-piercing center axes (+/- X, Y, Z) so ring alignment with block faces is unmistakable.
    batch.Clear();
    batch.Reserve(36);
    const float axisLen = radius * 0.86f;
    AppendRibbonSegment(batch, VAdd(center, VGet(-axisLen, 0, 0)), VAdd(center, VGet(axisLen, 0, 0)),
        cameraPos, worldPerPx * 1.4f, GetColorU8(245, 90, 90, 255));
    AppendRibbonSegment(batch, VAdd(center, VGet(0, -axisLen, 0)), VAdd(center, VGet(0, axisLen, 0)),
        cameraPos, worldPerPx * 1.4f, GetColorU8(85, 240, 125, 255));
    AppendRibbonSegment(batch, VAdd(center, VGet(0, 0, -axisLen)), VAdd(center, VGet(0, 0, axisLen)),
        cameraPos, worldPerPx * 1.4f, GetColorU8(90, 175, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 115);

    constexpr RotateAxis kAxes[3] = { RotateAxis::X, RotateAxis::Y, RotateAxis::Z };
    const COLOR_U8 white = GetColorU8(250, 252, 255, 255);
    for (int pass = 0; pass < 2; ++pass) {
        for (RotateAxis axis : kAxes) {
            const bool isDragged = state.isDragging && (state.dragAxis == axis);
            const bool isHovered = !state.isDragging && state.hoveredAxis && (*state.hoveredAxis == axis);
            const bool emphasized = isDragged || isHovered;
            if ((pass == 0 && emphasized) || (pass == 1 && !emphasized)) continue;

            const bool dimmed = state.isDragging && !isDragged;
            const COLOR_U8 col = AxisColorU8(axis, emphasized, dimmed);
            const float halfW = worldPerPx * (emphasized ? 5.0f : (dimmed ? 2.0f : 3.2f));
            const int alpha = dimmed ? 120 : 255;

            VECTOR u{}, v{};
            GetAxisBasis(axis, u, v);
            DrawRibbonRing(batch, center, u, v, cameraPos, radius, halfW, col, alpha);

            // 90-degree face-piercing knobs (0, 90, 180, 270 deg)
            batch.Clear();
            batch.Reserve(48);
            const float knobOuter = worldPerPx * (emphasized ? 8.5f : (dimmed ? 4.0f : 6.2f));
            const float knobInner = knobOuter * 0.62f;
            for (int q = 0; q < 4; ++q) {
                const VECTOR kp = RingPoint(center, u, v, radius, static_cast<float>(q) * kHalfPi);
                AppendBillboardDiamond(batch, kp, cameraPos, knobOuter, white);
                AppendBillboardDiamond(batch, kp, cameraPos, knobInner, col);
            }
            batch.FlushTriangles(DX_NONE_GRAPH, TRUE, alpha);
        }
    }

    if (state.isDragging) {
        VECTOR u{}, v{};
        GetAxisBasis(state.dragAxis, u, v);
        DrawSnapSectorAndGuides(batch, center, u, v, cameraPos, radius, worldPerPx, state);
    }
}

} // namespace VoxelRotateGizmo
} // namespace Core3D
