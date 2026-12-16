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

Vec3 RingPoint(const Vec3& center, const Vec3& u, const Vec3& v, float radius, float angle) {
    return center + u * (radius * std::cos(angle)) + v * (radius * std::sin(angle));
}

Vec3 RingTangent(const Vec3& u, const Vec3& v, float angle) {
    return u * (-std::sin(angle)) + v * std::cos(angle);
}

Vec3 ComputeBillboardSide(
    const Vec3& pos, const Vec3& dir, const Vec3& camPos,
    float halfWidth, const Vec3& fallback) {

    const Vec3 view = SafeNormalize(pos - camPos, Vec3(0.0f, 0.0f, 1.0f));
    Vec3 side = glm::cross(dir, view);
    if (VecLength(side) < 1e-4f) {
        side = glm::cross(dir, Vec3(0.0f, 1.0f, 0.0f));
    }
    return SafeNormalize(side, fallback) * halfWidth;
}

void AppendRibbonSegment(
    DynamicMeshBatch& batch,
    const Vec3& p0, const Vec3& p1, const Vec3& camPos,
    float halfWidth, const ColorU8& col) {

    const Vec3 dir = SafeNormalize(p1 - p0, Vec3(1.0f, 0.0f, 0.0f));
    const Vec3 mid = (p0 + p1) * 0.5f;
    const Vec3 side = ComputeBillboardSide(mid, dir, camPos, halfWidth, Vec3(1.0f, 0.0f, 0.0f));
    batch.AppendQuad(p0 - side, p0 + side, p1 + side, p1 - side, col);
}

void AppendBillboardDiamond(
    DynamicMeshBatch& batch,
    const Vec3& pos, const Vec3& camPos,
    float halfSize, const ColorU8& col) {

    const Vec3 fwd = SafeNormalize(pos - camPos, Vec3(0.0f, 0.0f, 1.0f));
    Vec3 right = glm::cross(Vec3(0.0f, 1.0f, 0.0f), fwd);
    if (VecLength(right) < 1e-4f) {
        right = glm::cross(Vec3(1.0f, 0.0f, 0.0f), fwd);
    }
    right = SafeNormalize(right, Vec3(1.0f, 0.0f, 0.0f)) * halfSize;
    const Vec3 up = SafeNormalize(glm::cross(fwd, right), Vec3(0.0f, 1.0f, 0.0f)) * halfSize;
    batch.AppendQuad(pos + up, pos + right, pos - up, pos - right, col);
}

void AppendArrowCone(
    DynamicMeshBatch& batch,
    const Vec3& baseCenter, const Vec3& dir, float coneLen, float coneRadius, const ColorU8& col) {

    Vec3 u = glm::cross(dir, Vec3(0.0f, 1.0f, 0.0f));
    if (VecLength(u) < 1e-4f) {
        u = glm::cross(dir, Vec3(1.0f, 0.0f, 0.0f));
    }
    u = SafeNormalize(u, Vec3(1.0f, 0.0f, 0.0f));
    const Vec3 v = SafeNormalize(glm::cross(dir, u), Vec3(0.0f, 0.0f, 1.0f));
    const Vec3 tip = baseCenter + dir * coneLen;
    const Vec3 norm(0.0f, 1.0f, 0.0f);

    constexpr int kSides = 10;
    for (int i = 0; i < kSides; ++i) {
        const float a0 = (static_cast<float>(i) / static_cast<float>(kSides)) * kTwoPi;
        const float a1 = (static_cast<float>(i + 1) / static_cast<float>(kSides)) * kTwoPi;
        const Vec3 p0 = baseCenter + u * (coneRadius * std::cos(a0)) + v * (coneRadius * std::sin(a0));
        const Vec3 p1 = baseCenter + u * (coneRadius * std::cos(a1)) + v * (coneRadius * std::sin(a1));
        batch.AppendTriangle(MakeMeshVertex(tip, norm, col), MakeMeshVertex(p0, norm, col), MakeMeshVertex(p1, norm, col));
        batch.AppendTriangle(MakeMeshVertex(baseCenter, norm, col), MakeMeshVertex(p1, norm, col), MakeMeshVertex(p0, norm, col));
    }
}

ColorU8 HandleColorU8(ModelGizmoHandle handle, bool emphasized, bool dimmed) {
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
        default: return MakeColorU8(255, 255, 255, 255);
    }
    const int st = emphasized ? 1 : (dimmed ? 2 : 0);
    const auto& rgb = kPalette[st][idx];
    return MakeColorU8(rgb[0], rgb[1], rgb[2], 255);
}

void DrawPlanePatch(
    DynamicMeshBatch& batch,
    const Vec3& pivot, float scale, const Vec3& camPos, float worldPerPx,
    ModelGizmoHandle plane, const Vec3& u, const Vec3& v,
    bool emphasized, bool dimmed) {

    const float a = scale * kPlanePatchMin;
    const float b = scale * kPlanePatchMax;
    const Vec3 p0 = pivot + u * a + v * a;
    const Vec3 p1 = pivot + u * b + v * a;
    const Vec3 p2 = pivot + u * b + v * b;
    const Vec3 p3 = pivot + u * a + v * b;
    const ColorU8 col = HandleColorU8(plane, emphasized, dimmed);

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
    const Vec3& pivot, float scale, const Vec3& camPos, float worldPerPx,
    const ModelTransformGizmoState& state) {

    if (state.isDragging) {
        batch.Clear();
        batch.Reserve(18);
        const ColorU8 guideCol = MakeColorU8(255, 232, 95, 255);
        AppendRibbonSegment(batch, state.dragStartPivot, pivot, camPos, worldPerPx * 2.2f, guideCol);
        AppendBillboardDiamond(batch, state.dragStartPivot, camPos, worldPerPx * 5.0f, guideCol);
        batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 230);
    }

    struct PlaneSpec { ModelGizmoHandle h; Vec3 u; Vec3 v; };
    const PlaneSpec planes[3] = {
        { ModelGizmoHandle::PlaneXY, Vec3(1, 0, 0), Vec3(0, 1, 0) },
        { ModelGizmoHandle::PlaneYZ, Vec3(0, 1, 0), Vec3(0, 0, 1) },
        { ModelGizmoHandle::PlaneXZ, Vec3(1, 0, 0), Vec3(0, 0, 1) },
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
            const ColorU8 col = HandleColorU8(axis, emphasized, dimmed);
            const Vec3 dir = GetAxisVector(axis);
            const float shaftLen = scale * 0.90f;
            const float coneLen = scale * 0.24f;
            const float coneRad = std::max(worldPerPx * (emphasized ? 9.5f : 7.0f), scale * 0.075f);
            const float shaftHalfW = worldPerPx * (emphasized ? 4.6f : (dimmed ? 2.0f : 3.2f));
            const Vec3 shaftEnd = pivot + dir * shaftLen;

            batch.Clear();
            batch.Reserve(80);
            AppendRibbonSegment(batch, pivot, shaftEnd, camPos, shaftHalfW, col);
            AppendArrowCone(batch, shaftEnd, dir, coneLen, coneRad, col);
            batch.FlushTriangles(DX_NONE_GRAPH, TRUE, dimmed ? 120 : 255);
        }
    }

    batch.Clear();
    batch.Reserve(6);
    AppendBillboardDiamond(batch, pivot, camPos, worldPerPx * 5.2f, MakeColorU8(245, 250, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 255);
}

void DrawRibbonRing(
    DynamicMeshBatch& batch,
    const Vec3& center, const Vec3& u, const Vec3& v, const Vec3& camPos,
    float radius, float halfWidth, const ColorU8& col, int alpha) {

    batch.Clear();
    batch.Reserve(static_cast<size_t>(kRingSegments) * 6);
    Vec3 prev = RingPoint(center, u, v, radius, 0.0f);
    Vec3 prevSide = ComputeBillboardSide(prev, RingTangent(u, v, 0.0f), camPos, halfWidth, u);
    for (int i = 1; i <= kRingSegments; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * kTwoPi;
        const Vec3 curr = RingPoint(center, u, v, radius, angle);
        const Vec3 currSide = ComputeBillboardSide(curr, RingTangent(u, v, angle), camPos, halfWidth, u);
        batch.AppendQuad(prev - prevSide, prev + prevSide, curr + currSide, curr - currSide, col);
        prev = curr;
        prevSide = currSide;
    }
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, alpha);
}

void DrawContinuousRotateArc(
    DynamicMeshBatch& batch,
    const Vec3& center, const Vec3& u, const Vec3& v, const Vec3& camPos,
    float radius, float worldPerPx, const ModelTransformGizmoState& state) {

    const float startAngle = state.dragStartAngle;
    const float delta = state.dragAccumulatedRad;
    const float liveAngle = startAngle + delta;

    if (std::fabs(delta) > 1e-3f) {
        const float clampedDelta = std::clamp(delta, -kTwoPi, kTwoPi);
        const int segs = std::clamp(static_cast<int>(std::ceil(std::fabs(clampedDelta) * 14.0f)), 4, 72);
        batch.Clear();
        batch.Reserve(static_cast<size_t>(segs) * 3);
        const Vec3 norm(0.0f, 1.0f, 0.0f);
        const ColorU8 sectorCol = MakeColorU8(110, 235, 255, 255);
        for (int i = 0; i < segs; ++i) {
            const float a0 = startAngle + clampedDelta * (static_cast<float>(i) / static_cast<float>(segs));
            const float a1 = startAngle + clampedDelta * (static_cast<float>(i + 1) / static_cast<float>(segs));
            batch.AppendTriangle(
                MakeMeshVertex(center, norm, sectorCol),
                MakeMeshVertex(RingPoint(center, u, v, radius * 0.96f, a0), norm, sectorCol),
                MakeMeshVertex(RingPoint(center, u, v, radius * 0.96f, a1), norm, sectorCol));
        }
        batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 78);
    }

    batch.Clear();
    batch.Reserve(24);
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius, startAngle),
        camPos, worldPerPx * 2.0f, MakeColorU8(230, 235, 245, 255));
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius * 1.10f, liveAngle),
        camPos, worldPerPx * 3.0f, MakeColorU8(255, 238, 95, 255));
    AppendBillboardDiamond(batch, RingPoint(center, u, v, radius, liveAngle),
        camPos, worldPerPx * 6.0f, MakeColorU8(120, 245, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 255);
}

void DrawRotateGizmo(
    DynamicMeshBatch& batch,
    const Vec3& pivot, float radius, const Vec3& camPos, float worldPerPx,
    const ModelTransformGizmoState& state) {

    batch.Clear();
    batch.Reserve(36);
    const float axisLen = radius * 0.55f;
    AppendRibbonSegment(batch, pivot + Vec3(-axisLen, 0, 0), pivot + Vec3(axisLen, 0, 0),
        camPos, worldPerPx * 1.2f, MakeColorU8(245, 90, 90, 255));
    AppendRibbonSegment(batch, pivot + Vec3(0, -axisLen, 0), pivot + Vec3(0, axisLen, 0),
        camPos, worldPerPx * 1.2f, MakeColorU8(85, 240, 125, 255));
    AppendRibbonSegment(batch, pivot + Vec3(0, 0, -axisLen), pivot + Vec3(0, 0, axisLen),
        camPos, worldPerPx * 1.2f, MakeColorU8(90, 175, 255, 255));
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
            const ColorU8 col = HandleColorU8(axis, emphasized, dimmed);
            const float halfW = worldPerPx * (emphasized ? 4.8f : (dimmed ? 2.0f : 3.0f));
            const int alpha = dimmed ? 115 : 255;

            Vec3 u{}, v{};
            GetRotateAxisBasis(axis, u, v);
            DrawRibbonRing(batch, pivot, u, v, camPos, radius, halfW, col, alpha);
        }
    }

    if (state.isDragging) {
        Vec3 u{}, v{};
        GetRotateAxisBasis(state.dragHandle, u, v);
        DrawContinuousRotateArc(batch, pivot, u, v, camPos, radius, worldPerPx, state);
    }
}

} // namespace

void Draw(
    const Vec3& pivot, float gizmoScale, const Vec3& cameraPos,
    const ModelTransformGizmoState& state) {

    if (state.mode == ModelGizmoMode::None) {
        return;
    }

    ScopedLighting noLight(false);
    ScopedZBuffer noZTest(false);
    ScopedZWrite noZWrite(false);
    ScopedBackCulling noCull(false);

    DynamicMeshBatch& batch = VoxelRenderer3D::GetScratchBatch();
    const float camDist = (std::max)(0.5f, VecLength(pivot - cameraPos));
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
