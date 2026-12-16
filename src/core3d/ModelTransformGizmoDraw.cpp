#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelTransformGizmo.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelRenderer3D.h"
#include <algorithm>
#include <cmath>

namespace Core3D {
namespace ModelTransformGizmo {

namespace {

VECTOR SafeNorm(const VECTOR& v, const VECTOR& fallback) {
    const float len = VSize(v);
    return (len > 1e-5f) ? VScale(v, 1.0f / len) : fallback;
}

VECTOR RingPoint(const VECTOR& center, const VECTOR& u, const VECTOR& v, float radius, float angle) {
    return VAdd(center, VAdd(VScale(u, radius * std::cos(angle)), VScale(v, radius * std::sin(angle))));
}

VECTOR RingTangent(const VECTOR& u, const VECTOR& v, float angle) {
    return VAdd(VScale(u, -std::sin(angle)), VScale(v, std::cos(angle)));
}

VECTOR ComputeBillboardSide(
    const VECTOR& pos, const VECTOR& dir, const VECTOR& camPos,
    float halfWidth, const VECTOR& fallback) {

    const VECTOR view = SafeNorm(VSub(pos, camPos), VGet(0.0f, 0.0f, 1.0f));
    VECTOR side = VCross(dir, view);
    if (VSize(side) < 1e-4f) {
        side = VCross(dir, VGet(0.0f, 1.0f, 0.0f));
    }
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
    if (VSize(right) < 1e-4f) {
        right = VCross(VGet(1.0f, 0.0f, 0.0f), fwd);
    }
    right = VScale(SafeNorm(right, VGet(1.0f, 0.0f, 0.0f)), halfSize);
    const VECTOR up = VScale(SafeNorm(VCross(fwd, right), VGet(0.0f, 1.0f, 0.0f)), halfSize);
    batch.AppendQuad(VAdd(pos, up), VAdd(pos, right), VSub(pos, up), VSub(pos, right), col);
}

void AppendArrowCone(
    DynamicMeshBatch& batch,
    const VECTOR& baseCenter, const VECTOR& dir, float coneLen, float coneRadius, const COLOR_U8& col) {

    VECTOR u = VCross(dir, VGet(0.0f, 1.0f, 0.0f));
    if (VSize(u) < 1e-4f) {
        u = VCross(dir, VGet(1.0f, 0.0f, 0.0f));
    }
    u = SafeNorm(u, VGet(1.0f, 0.0f, 0.0f));
    const VECTOR v = SafeNorm(VCross(dir, u), VGet(0.0f, 0.0f, 1.0f));
    const VECTOR tip = VAdd(baseCenter, VScale(dir, coneLen));
    const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);

    constexpr int kSides = 10;
    for (int i = 0; i < kSides; ++i) {
        const float a0 = (static_cast<float>(i) / static_cast<float>(kSides)) * kTwoPi;
        const float a1 = (static_cast<float>(i + 1) / static_cast<float>(kSides)) * kTwoPi;
        const VECTOR p0 = VAdd(baseCenter, VAdd(VScale(u, coneRadius * std::cos(a0)), VScale(v, coneRadius * std::sin(a0))));
        const VECTOR p1 = VAdd(baseCenter, VAdd(VScale(u, coneRadius * std::cos(a1)), VScale(v, coneRadius * std::sin(a1))));
        batch.AppendTriangle(MakeVertex3D(tip, norm, col), MakeVertex3D(p0, norm, col), MakeVertex3D(p1, norm, col));
        batch.AppendTriangle(MakeVertex3D(baseCenter, norm, col), MakeVertex3D(p1, norm, col), MakeVertex3D(p0, norm, col));
    }
}

COLOR_U8 HandleColorU8(ModelGizmoHandle handle, bool emphasized, bool dimmed) {
    // [state: 0=normal, 1=emphasized, 2=dimmed][idx: 0=X/YZ, 1=Y/XZ, 2=Z/XY]
    static constexpr uint8_t kPalette[3][3][3] = {
        { { 245,  78,  78 }, {  72, 235, 118 }, {  82, 168, 255 } },
        { { 255, 210, 110 }, { 185, 255, 135 }, { 145, 230, 255 } },
        { { 140,  58,  58 }, {  58, 135,  78 }, {  58, 100, 150 } },
    };
    int idx = 0;
    switch (handle) {
        case ModelGizmoHandle::AxisX:
        case ModelGizmoHandle::PlaneYZ: idx = 0; break;
        case ModelGizmoHandle::AxisY:
        case ModelGizmoHandle::PlaneXZ: idx = 1; break;
        case ModelGizmoHandle::AxisZ:
        case ModelGizmoHandle::PlaneXY: idx = 2; break;
        default: return GetColorU8(255, 255, 255, 255);
    }
    const int st = emphasized ? 1 : (dimmed ? 2 : 0);
    const auto& rgb = kPalette[st][idx];
    return GetColorU8(rgb[0], rgb[1], rgb[2], 255);
}

void DrawPlanePatch(
    DynamicMeshBatch& batch,
    const VECTOR& pivot, float scale, const VECTOR& camPos, float worldPerPx,
    ModelGizmoHandle plane, const VECTOR& u, const VECTOR& v,
    bool emphasized, bool dimmed) {

    const float a = scale * kPlanePatchMin;
    const float b = scale * kPlanePatchMax;
    const VECTOR p0 = VAdd(pivot, VAdd(VScale(u, a), VScale(v, a)));
    const VECTOR p1 = VAdd(pivot, VAdd(VScale(u, b), VScale(v, a)));
    const VECTOR p2 = VAdd(pivot, VAdd(VScale(u, b), VScale(v, b)));
    const VECTOR p3 = VAdd(pivot, VAdd(VScale(u, a), VScale(v, b)));
    const COLOR_U8 col = HandleColorU8(plane, emphasized, dimmed);

    batch.Clear();
    batch.Reserve(6);
    batch.AppendQuad(p0, p1, p2, p3, col);
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, emphasized ? 130 : (dimmed ? 32 : 70));

    batch.Clear();
    batch.Reserve(24);
    const float edgeW = worldPerPx * (emphasized ? 2.4f : 1.4f);
    AppendRibbonSegment(batch, p0, p1, camPos, edgeW, col);
    AppendRibbonSegment(batch, p1, p2, camPos, edgeW, col);
    AppendRibbonSegment(batch, p2, p3, camPos, edgeW, col);
    AppendRibbonSegment(batch, p3, p0, camPos, edgeW, col);
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, dimmed ? 90 : 225);
}

void DrawTranslateGizmo(
    DynamicMeshBatch& batch,
    const VECTOR& pivot, float scale, const VECTOR& camPos, float worldPerPx,
    const ModelTransformGizmoState& state) {

    if (state.isDragging) {
        batch.Clear();
        batch.Reserve(18);
        const COLOR_U8 guideCol = GetColorU8(255, 232, 95, 255);
        AppendRibbonSegment(batch, state.dragStartPivot, pivot, camPos, worldPerPx * 2.2f, guideCol);
        AppendBillboardDiamond(batch, state.dragStartPivot, camPos, worldPerPx * 5.0f, guideCol);
        batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 230);
    }

    struct PlaneSpec { ModelGizmoHandle h; VECTOR u; VECTOR v; };
    const PlaneSpec planes[3] = {
        { ModelGizmoHandle::PlaneXY, VGet(1, 0, 0), VGet(0, 1, 0) },
        { ModelGizmoHandle::PlaneYZ, VGet(0, 1, 0), VGet(0, 0, 1) },
        { ModelGizmoHandle::PlaneXZ, VGet(1, 0, 0), VGet(0, 0, 1) },
    };
    for (const auto& pl : planes) {
        const bool isDragged = state.isDragging && (state.dragHandle == pl.h);
        const bool isHovered = !state.isDragging && (state.hoveredHandle == pl.h);
        const bool emphasized = isDragged || isHovered;
        const bool dimmed = state.isDragging && !isDragged;
        DrawPlanePatch(batch, pivot, scale, camPos, worldPerPx, pl.h, pl.u, pl.v, emphasized, dimmed);
    }

    constexpr ModelGizmoHandle kAxes[3] = {
        ModelGizmoHandle::AxisX, ModelGizmoHandle::AxisY, ModelGizmoHandle::AxisZ
    };
    for (int pass = 0; pass < 2; ++pass) {
        for (ModelGizmoHandle axis : kAxes) {
            const bool isDragged = state.isDragging && (state.dragHandle == axis);
            const bool isHovered = !state.isDragging && (state.hoveredHandle == axis);
            const bool emphasized = isDragged || isHovered;
            if ((pass == 0 && emphasized) || (pass == 1 && !emphasized)) {
                continue;
            }
            const bool dimmed = state.isDragging && !isDragged;
            const COLOR_U8 col = HandleColorU8(axis, emphasized, dimmed);
            const VECTOR dir = GetAxisVector(axis);
            const float shaftLen = scale * 0.90f;
            const float coneLen = scale * 0.24f;
            const float coneRad = std::max(worldPerPx * (emphasized ? 9.5f : 7.0f), scale * 0.075f);
            const float shaftHalfW = worldPerPx * (emphasized ? 4.6f : (dimmed ? 2.0f : 3.2f));
            const VECTOR shaftEnd = VAdd(pivot, VScale(dir, shaftLen));

            batch.Clear();
            batch.Reserve(80);
            AppendRibbonSegment(batch, pivot, shaftEnd, camPos, shaftHalfW, col);
            AppendArrowCone(batch, shaftEnd, dir, coneLen, coneRad, col);
            batch.FlushTriangles(DX_NONE_GRAPH, TRUE, dimmed ? 120 : 255);
        }
    }

    batch.Clear();
    batch.Reserve(6);
    AppendBillboardDiamond(batch, pivot, camPos, worldPerPx * 5.2f, GetColorU8(245, 250, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 255);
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

void DrawContinuousRotateArc(
    DynamicMeshBatch& batch,
    const VECTOR& center, const VECTOR& u, const VECTOR& v, const VECTOR& camPos,
    float radius, float worldPerPx, const ModelTransformGizmoState& state) {

    const float startAngle = state.dragStartAngle;
    const float delta = state.dragAccumulatedRad;
    const float liveAngle = startAngle + delta;

    if (std::fabs(delta) > 1e-3f) {
        const float clampedDelta = std::clamp(delta, -kTwoPi, kTwoPi);
        const int segs = std::clamp(static_cast<int>(std::ceil(std::fabs(clampedDelta) * 14.0f)), 4, 72);
        batch.Clear();
        batch.Reserve(static_cast<size_t>(segs) * 3);
        const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);
        const COLOR_U8 sectorCol = GetColorU8(110, 235, 255, 255);
        for (int i = 0; i < segs; ++i) {
            const float a0 = startAngle + clampedDelta * (static_cast<float>(i) / static_cast<float>(segs));
            const float a1 = startAngle + clampedDelta * (static_cast<float>(i + 1) / static_cast<float>(segs));
            batch.AppendTriangle(
                MakeVertex3D(center, norm, sectorCol),
                MakeVertex3D(RingPoint(center, u, v, radius * 0.96f, a0), norm, sectorCol),
                MakeVertex3D(RingPoint(center, u, v, radius * 0.96f, a1), norm, sectorCol));
        }
        batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 78);
    }

    batch.Clear();
    batch.Reserve(24);
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius, startAngle),
        camPos, worldPerPx * 2.0f, GetColorU8(230, 235, 245, 255));
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius * 1.10f, liveAngle),
        camPos, worldPerPx * 3.0f, GetColorU8(255, 238, 95, 255));
    AppendBillboardDiamond(batch, RingPoint(center, u, v, radius, liveAngle),
        camPos, worldPerPx * 6.0f, GetColorU8(120, 245, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 255);
}

void DrawRotateGizmo(
    DynamicMeshBatch& batch,
    const VECTOR& pivot, float radius, const VECTOR& camPos, float worldPerPx,
    const ModelTransformGizmoState& state) {

    batch.Clear();
    batch.Reserve(36);
    const float axisLen = radius * 0.55f;
    AppendRibbonSegment(batch, VAdd(pivot, VGet(-axisLen, 0, 0)), VAdd(pivot, VGet(axisLen, 0, 0)),
        camPos, worldPerPx * 1.2f, GetColorU8(245, 90, 90, 255));
    AppendRibbonSegment(batch, VAdd(pivot, VGet(0, -axisLen, 0)), VAdd(pivot, VGet(0, axisLen, 0)),
        camPos, worldPerPx * 1.2f, GetColorU8(85, 240, 125, 255));
    AppendRibbonSegment(batch, VAdd(pivot, VGet(0, 0, -axisLen)), VAdd(pivot, VGet(0, 0, axisLen)),
        camPos, worldPerPx * 1.2f, GetColorU8(90, 175, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 100);

    constexpr ModelGizmoHandle kAxes[3] = {
        ModelGizmoHandle::AxisX, ModelGizmoHandle::AxisY, ModelGizmoHandle::AxisZ
    };
    for (int pass = 0; pass < 2; ++pass) {
        for (ModelGizmoHandle axis : kAxes) {
            const bool isDragged = state.isDragging && (state.dragHandle == axis);
            const bool isHovered = !state.isDragging && (state.hoveredHandle == axis);
            const bool emphasized = isDragged || isHovered;
            if ((pass == 0 && emphasized) || (pass == 1 && !emphasized)) {
                continue;
            }
            const bool dimmed = state.isDragging && !isDragged;
            const COLOR_U8 col = HandleColorU8(axis, emphasized, dimmed);
            const float halfW = worldPerPx * (emphasized ? 4.8f : (dimmed ? 2.0f : 3.0f));
            const int alpha = dimmed ? 115 : 255;

            VECTOR u{}, v{};
            GetRotateAxisBasis(axis, u, v);
            DrawRibbonRing(batch, pivot, u, v, camPos, radius, halfW, col, alpha);
        }
    }

    if (state.isDragging) {
        VECTOR u{}, v{};
        GetRotateAxisBasis(state.dragHandle, u, v);
        DrawContinuousRotateArc(batch, pivot, u, v, camPos, radius, worldPerPx, state);
    }
}

} // namespace

void Draw(
    const VECTOR& pivot, float gizmoScale, const VECTOR& cameraPos,
    const ModelTransformGizmoState& state) {

    if (state.mode == ModelGizmoMode::None) {
        return;
    }

    ScopedLighting noLight(false);
    ScopedZBuffer noZTest(false);
    ScopedZWrite noZWrite(false);
    ScopedBackCulling noCull(false);

    DynamicMeshBatch& batch = VoxelRenderer3D::GetScratchBatch();
    const float camDist = (std::max)(0.5f, VSize(VSub(pivot, cameraPos)));
    const float worldPerPx = std::clamp(camDist * 0.0017f, 0.002f, gizmoScale * 0.08f);

    if (state.mode == ModelGizmoMode::Translate) {
        DrawTranslateGizmo(batch, pivot, gizmoScale, cameraPos, worldPerPx, state);
    }
    else if (state.mode == ModelGizmoMode::Rotate) {
        DrawRotateGizmo(batch, pivot, gizmoScale, cameraPos, worldPerPx, state);
    }
}

} // namespace ModelTransformGizmo
} // namespace Core3D

