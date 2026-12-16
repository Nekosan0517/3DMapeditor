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

Vec3 ComputeBillboardSide(
    const Vec3& pos, const Vec3& dir, const Vec3& camPos,
    float halfWidth, const Vec3& fallback) {

    const Vec3 view = SafeNormalize(pos - camPos, Vec3(0.0f, 0.0f, 1.0f));
    Vec3 side = glm::cross(dir, view);
    if (VecLength(side) < 1e-4f) side = glm::cross(dir, Vec3(0.0f, 1.0f, 0.0f));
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
    if (VecLength(right) < 1e-4f) right = glm::cross(Vec3(1.0f, 0.0f, 0.0f), fwd);
    right = SafeNormalize(right, Vec3(1.0f, 0.0f, 0.0f)) * halfSize;
    const Vec3 up = SafeNormalize(glm::cross(fwd, right), Vec3(0.0f, 1.0f, 0.0f)) * halfSize;
    batch.AppendQuad(pos + up, pos + right, pos - up, pos - right, col);
}

ColorU8 AxisColorU8(RotateAxis axis, bool emphasized, bool dimmed) {
    // [state: 0=normal, 1=emphasized, 2=dimmed][axis: X, Y, Z][r, g, b]
    static constexpr uint8_t kPalette[3][3][3] = {
        { { 245,  78,  78 }, {  72, 235, 118 }, {  82, 168, 255 } },
        { { 255, 200, 105 }, { 180, 255, 130 }, { 135, 225, 255 } },
        { { 140,  58,  58 }, {  58, 135,  78 }, {  58, 100, 150 } },
    };
    const int stateIdx = emphasized ? 1 : (dimmed ? 2 : 0);
    const int axisIdx = static_cast<int>(axis);
    if (axisIdx < 0 || axisIdx > 2) return MakeColorU8(255, 255, 255, 255);
    const auto& rgb = kPalette[stateIdx][axisIdx];
    return MakeColorU8(rgb[0], rgb[1], rgb[2], 255);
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

void DrawSnapSectorAndGuides(
    DynamicMeshBatch& batch,
    const Vec3& center, const Vec3& u, const Vec3& v, const Vec3& camPos,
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
        const Vec3 norm(0.0f, 1.0f, 0.0f);
        const ColorU8 sectorCol = MakeColorU8(255, 232, 90, 255);
        for (int i = 0; i < segs; ++i) {
            const float a0 = baseAngle + clampedDelta * (static_cast<float>(i) / static_cast<float>(segs));
            const float a1 = baseAngle + clampedDelta * (static_cast<float>(i + 1) / static_cast<float>(segs));
            batch.AppendTriangle(
                MakeMeshVertex(center, norm, sectorCol),
                MakeMeshVertex(RingPoint(center, u, v, radius * 0.96f, a0), norm, sectorCol),
                MakeMeshVertex(RingPoint(center, u, v, radius * 0.96f, a1), norm, sectorCol));
        }
        batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 82);
    }

    batch.Clear();
    batch.Reserve(30);
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius, baseAngle),
        camPos, worldPerPx * 2.2f, MakeColorU8(230, 235, 245, 255));
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius * 1.12f, snappedEndAngle),
        camPos, worldPerPx * 3.4f, MakeColorU8(255, 242, 95, 255));
    AppendRibbonSegment(batch, center, RingPoint(center, u, v, radius * 0.98f, liveAngle),
        camPos, worldPerPx * 1.5f, MakeColorU8(120, 240, 255, 255));
    AppendBillboardDiamond(batch, RingPoint(center, u, v, radius, liveAngle),
        camPos, worldPerPx * 5.5f, MakeColorU8(120, 240, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 255);
}

} // namespace

void Draw(const Vec3& center, float radius, const Vec3& cameraPos, const RotateGizmoState& state) {
    ScopedLighting noLight(false);
    ScopedZBuffer noZTest(false);
    ScopedZWrite noZWrite(false);
    ScopedBackCulling noCull(false);

    DynamicMeshBatch& batch = VoxelRenderer3D::GetScratchBatch();
    const float camDist = (std::max)(1.0f, VecLength(center - cameraPos));
    const float worldPerPx = std::clamp(camDist * 0.00165f, 0.003f, radius * 0.09f);

    // Face-piercing center axes (+/- X, Y, Z) so ring alignment with block faces is unmistakable.
    batch.Clear();
    batch.Reserve(36);
    const float axisLen = radius * 0.86f;
    AppendRibbonSegment(batch, center + Vec3(-axisLen, 0.0f, 0.0f), center + Vec3(axisLen, 0.0f, 0.0f),
        cameraPos, worldPerPx * 1.4f, MakeColorU8(245, 90, 90, 255));
    AppendRibbonSegment(batch, center + Vec3(0.0f, -axisLen, 0.0f), center + Vec3(0.0f, axisLen, 0.0f),
        cameraPos, worldPerPx * 1.4f, MakeColorU8(85, 240, 125, 255));
    AppendRibbonSegment(batch, center + Vec3(0.0f, 0.0f, -axisLen), center + Vec3(0.0f, 0.0f, axisLen),
        cameraPos, worldPerPx * 1.4f, MakeColorU8(90, 175, 255, 255));
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, 115);

    constexpr RotateAxis kAxes[3] = { RotateAxis::X, RotateAxis::Y, RotateAxis::Z };
    const ColorU8 white = MakeColorU8(250, 252, 255, 255);
    for (int pass = 0; pass < 2; ++pass) {
        for (RotateAxis axis : kAxes) {
            const bool isDragged = state.isDragging && (state.dragAxis == axis);
            const bool isHovered = !state.isDragging && state.hoveredAxis && (*state.hoveredAxis == axis);
            const bool emphasized = isDragged || isHovered;
            if ((pass == 0 && emphasized) || (pass == 1 && !emphasized)) continue;

            const bool dimmed = state.isDragging && !isDragged;
            const ColorU8 col = AxisColorU8(axis, emphasized, dimmed);
            const float halfW = worldPerPx * (emphasized ? 5.0f : (dimmed ? 2.0f : 3.2f));
            const int alpha = dimmed ? 120 : 255;

            Vec3 u{}, v{};
            GetAxisBasis(axis, u, v);
            DrawRibbonRing(batch, center, u, v, cameraPos, radius, halfW, col, alpha);

            // 90-degree face-piercing knobs (0, 90, 180, 270 deg)
            batch.Clear();
            batch.Reserve(48);
            const float knobOuter = worldPerPx * (emphasized ? 8.5f : (dimmed ? 4.0f : 6.2f));
            const float knobInner = knobOuter * 0.62f;
            for (int q = 0; q < 4; ++q) {
                const Vec3 kp = RingPoint(center, u, v, radius, static_cast<float>(q) * kHalfPi);
                AppendBillboardDiamond(batch, kp, cameraPos, knobOuter, white);
                AppendBillboardDiamond(batch, kp, cameraPos, knobInner, col);
            }
            batch.FlushTriangles(DX_NONE_GRAPH, TRUE, alpha);
        }
    }

    if (state.isDragging) {
        Vec3 u{}, v{};
        GetAxisBasis(state.dragAxis, u, v);
        DrawSnapSectorAndGuides(batch, center, u, v, cameraPos, radius, worldPerPx, state);
    }
}

} // namespace VoxelRotateGizmo
} // namespace Core3D
