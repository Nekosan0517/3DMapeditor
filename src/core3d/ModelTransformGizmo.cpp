#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelTransformGizmo.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Core3D {
namespace ModelTransformGizmo {

namespace {

constexpr float kAxisHitThresholdPx = 18.0f;
constexpr float kMaxDragOffsetDelta = 32.0f;

bool PointInTriangle2D(
    float px, float py, float ax, float ay, float bx, float by, float cx, float cy) {

    const float c1 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    const float c2 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
    const float c3 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
    const bool hasNeg = (c1 < 0.0f) || (c2 < 0.0f) || (c3 < 0.0f);
    const bool hasPos = (c1 > 0.0f) || (c2 > 0.0f) || (c3 > 0.0f);
    return !(hasNeg && hasPos);
}

void GetPlaneAxes(ModelGizmoHandle plane, VECTOR& outU, VECTOR& outV, VECTOR& outNormal) {
    switch (plane) {
        case ModelGizmoHandle::PlaneXY:
            outU = VGet(1.0f, 0.0f, 0.0f);
            outV = VGet(0.0f, 1.0f, 0.0f);
            outNormal = VGet(0.0f, 0.0f, 1.0f);
            return;
        case ModelGizmoHandle::PlaneYZ:
            outU = VGet(0.0f, 1.0f, 0.0f);
            outV = VGet(0.0f, 0.0f, 1.0f);
            outNormal = VGet(1.0f, 0.0f, 0.0f);
            return;
        case ModelGizmoHandle::PlaneXZ:
        default:
            outU = VGet(1.0f, 0.0f, 0.0f);
            outV = VGet(0.0f, 0.0f, 1.0f);
            outNormal = VGet(0.0f, 1.0f, 0.0f);
            return;
    }
}

bool IsPlaneHandle(ModelGizmoHandle h) {
    return h == ModelGizmoHandle::PlaneXY ||
        h == ModelGizmoHandle::PlaneYZ ||
        h == ModelGizmoHandle::PlaneXZ;
}

bool ClosestParamOnAxis(const VECTOR& axisOrigin, const VECTOR& axisDir, const Ray3D& ray, float& outT) {
    const VECTOR w0 = VSub(axisOrigin, ray.origin);
    const float b = VDot(axisDir, ray.direction);
    const float denom = 1.0f - b * b;
    if (denom < 0.025f) {
        return false;
    }
    const float d = VDot(axisDir, w0);
    const float e = VDot(ray.direction, w0);
    const float t = (b * e - d) / denom;
    const float s = e + t * b;
    if (s <= 0.01f) {
        return false;
    }
    outT = t;
    return true;
}

bool IntersectRayPlane(const VECTOR& planeOrigin, const VECTOR& planeNormal, const Ray3D& ray, VECTOR& outHit) {
    const float denom = VDot(ray.direction, planeNormal);
    if (std::fabs(denom) < 0.05f) {
        return false;
    }
    const float s = VDot(VSub(planeOrigin, ray.origin), planeNormal) / denom;
    if (s <= 0.01f) {
        return false;
    }
    outHit = VAdd(ray.origin, VScale(ray.direction, s));
    return true;
}

ModelGizmoHandle HitTestTranslate(const VECTOR& pivot, float scale, int mouseX, int mouseY) {
    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);

    constexpr ModelGizmoHandle kAxes[3] = {
        ModelGizmoHandle::AxisX, ModelGizmoHandle::AxisY, ModelGizmoHandle::AxisZ
    };
    ModelGizmoHandle bestAxis = ModelGizmoHandle::None;
    float bestDistSq = kAxisHitThresholdPx * kAxisHitThresholdPx;
    float bestDepth = (std::numeric_limits<float>::max)();

    for (ModelGizmoHandle axis : kAxes) {
        const VECTOR dir = GetAxisVector(axis);
        const VECTOR s0 = ConvWorldPosToScreenPos(VAdd(pivot, VScale(dir, scale * 0.12f)));
        const VECTOR s1 = ConvWorldPosToScreenPos(VAdd(pivot, VScale(dir, scale * 1.14f)));
        if (s0.z < 0.0f || s0.z > 1.0f || s1.z < 0.0f || s1.z > 1.0f) {
            continue;
        }
        float segT = 0.0f;
        const float distSq = Detail::DistanceSqPointToSegment2D(mx, my, s0.x, s0.y, s1.x, s1.y, segT);
        const float depth = s0.z + (s1.z - s0.z) * segT;
        if (distSq < bestDistSq - 9.0f || (std::fabs(distSq - bestDistSq) <= 9.0f && depth < bestDepth)) {
            bestDistSq = distSq;
            bestDepth = depth;
            bestAxis = axis;
        }
    }
    if (bestAxis != ModelGizmoHandle::None) {
        return bestAxis;
    }

    constexpr ModelGizmoHandle kPlanes[3] = {
        ModelGizmoHandle::PlaneXY, ModelGizmoHandle::PlaneYZ, ModelGizmoHandle::PlaneXZ
    };
    ModelGizmoHandle bestPlane = ModelGizmoHandle::None;
    float bestPlaneDepth = (std::numeric_limits<float>::max)();
    const float a = scale * kPlanePatchMin;
    const float b = scale * kPlanePatchMax;

    for (ModelGizmoHandle plane : kPlanes) {
        VECTOR u{}, v{}, n{};
        GetPlaneAxes(plane, u, v, n);
        const VECTOR p0 = ConvWorldPosToScreenPos(VAdd(pivot, VAdd(VScale(u, a), VScale(v, a))));
        const VECTOR p1 = ConvWorldPosToScreenPos(VAdd(pivot, VAdd(VScale(u, b), VScale(v, a))));
        const VECTOR p2 = ConvWorldPosToScreenPos(VAdd(pivot, VAdd(VScale(u, b), VScale(v, b))));
        const VECTOR p3 = ConvWorldPosToScreenPos(VAdd(pivot, VAdd(VScale(u, a), VScale(v, b))));
        if (p0.z < 0.0f || p0.z > 1.0f || p1.z < 0.0f || p1.z > 1.0f ||
            p2.z < 0.0f || p2.z > 1.0f || p3.z < 0.0f || p3.z > 1.0f) {
            continue;
        }
        const bool inside =
            PointInTriangle2D(mx, my, p0.x, p0.y, p1.x, p1.y, p2.x, p2.y) ||
            PointInTriangle2D(mx, my, p0.x, p0.y, p2.x, p2.y, p3.x, p3.y);
        if (inside) {
            const float depth = 0.25f * (p0.z + p1.z + p2.z + p3.z);
            if (depth < bestPlaneDepth) {
                bestPlaneDepth = depth;
                bestPlane = plane;
            }
        }
    }
    return bestPlane;
}

} // namespace

namespace Detail {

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

} // namespace Detail

float ComputeGizmoScale(const VECTOR& boundsMin, const VECTOR& boundsMax, bool hasBounds) {
    if (!hasBounds) {
        return 0.78f;
    }
    const VECTOR sz = VSub(boundsMax, boundsMin);
    const float halfDiag = 0.5f * std::sqrt(sz.x * sz.x + sz.y * sz.y + sz.z * sz.z);
    return std::clamp(halfDiag * 1.15f + 0.18f, 0.65f, 3.2f);
}

VECTOR GetAxisVector(ModelGizmoHandle handle) {
    switch (handle) {
        case ModelGizmoHandle::AxisX: return VGet(1.0f, 0.0f, 0.0f);
        case ModelGizmoHandle::AxisY: return VGet(0.0f, 1.0f, 0.0f);
        case ModelGizmoHandle::AxisZ: return VGet(0.0f, 0.0f, 1.0f);
        default: return VGet(0.0f, 0.0f, 0.0f);
    }
}

void GetRotateAxisBasis(ModelGizmoHandle handle, VECTOR& outU, VECTOR& outV) {
    switch (handle) {
        case ModelGizmoHandle::AxisX:
            outU = VGet(0.0f, 1.0f, 0.0f);
            outV = VGet(0.0f, 0.0f, 1.0f);
            return;
        case ModelGizmoHandle::AxisY:
            outU = VGet(0.0f, 0.0f, 1.0f);
            outV = VGet(1.0f, 0.0f, 0.0f);
            return;
        case ModelGizmoHandle::AxisZ:
        default:
            outU = VGet(1.0f, 0.0f, 0.0f);
            outV = VGet(0.0f, 1.0f, 0.0f);
            return;
    }
}

ModelGizmoHandle HitTest(
    ModelGizmoMode mode, const VECTOR& pivot, float gizmoScale,
    int mouseX, int mouseY, float* outHitAngle) {

    if (mode == ModelGizmoMode::Translate) {
        return HitTestTranslate(pivot, gizmoScale, mouseX, mouseY);
    }
    if (mode == ModelGizmoMode::Rotate) {
        return Detail::HitTestRotate(pivot, gizmoScale, mouseX, mouseY, outHitAngle);
    }
    return ModelGizmoHandle::None;
}

void BeginDrag(
    ModelTransformGizmoState& state,
    ModelGizmoHandle handle,
    const ModelPlacementTransform& currentTransform,
    const VECTOR& pivot,
    const VECTOR& srcLocalCenter,
    float gizmoScale,
    const Camera3D& camera,
    int mouseX,
    int mouseY,
    float hitAngle) {

    state.isDragging = true;
    state.dragHandle = handle;
    state.dragStartTransform = ModelPlacement::Sanitize(currentTransform);
    state.dragStartPivot = pivot;
    state.dragStartLocalCenter = srcLocalCenter;
    state.dragCurrentDelta = VGet(0.0f, 0.0f, 0.0f);
    state.dragAccumulatedRad = 0.0f;
    state.dragStartMouseX = mouseX;
    state.dragStartMouseY = mouseY;

    if (state.mode == ModelGizmoMode::Rotate) {
        Detail::BeginRotateDrag(state, handle, pivot, gizmoScale, mouseX, mouseY, hitAngle);
        return;
    }

    if (state.mode == ModelGizmoMode::Translate) {
        const Ray3D ray = camera.ScreenToRay(mouseX, mouseY);
        if (IsPlaneHandle(handle)) {
            VECTOR u{}, v{}, n{};
            GetPlaneAxes(handle, u, v, n);
            state.useScreenAxisFallback = false;
            if (!IntersectRayPlane(pivot, n, ray, state.dragStartPlaneHit)) {
                state.dragStartPlaneHit = pivot;
            }
            return;
        }
        const VECTOR axisDir = GetAxisVector(handle);
        if (ClosestParamOnAxis(pivot, axisDir, ray, state.dragStartAxisT)) {
            state.useScreenAxisFallback = false;
            return;
        }
        state.useScreenAxisFallback = true;
        const VECTOR s0 = ConvWorldPosToScreenPos(pivot);
        const VECTOR s1 = ConvWorldPosToScreenPos(VAdd(pivot, VScale(axisDir, gizmoScale)));
        const float dx = s1.x - s0.x;
        const float dy = s1.y - s0.y;
        const float len = std::hypot(dx, dy);
        if (len > 4.0f) {
            state.screenAxisDirX = dx / len;
            state.screenAxisDirY = dy / len;
            state.screenWorldPerPx = gizmoScale / len;
        }
        else {
            state.screenAxisDirX = 1.0f;
            state.screenAxisDirY = 0.0f;
            state.screenWorldPerPx = 0.005f;
        }
    }
}

bool UpdateDrag(
    ModelTransformGizmoState& state,
    float gizmoScale,
    const Camera3D& camera,
    int mouseX,
    int mouseY,
    ModelPlacementTransform& outTransform) {

    if (!state.isDragging) {
        return false;
    }
    if (state.mode == ModelGizmoMode::Rotate) {
        return Detail::UpdateRotateDrag(state, gizmoScale, mouseX, mouseY, outTransform);
    }
    if (state.mode != ModelGizmoMode::Translate) {
        return false;
    }

    const Ray3D ray = camera.ScreenToRay(mouseX, mouseY);
    VECTOR delta = state.dragCurrentDelta;

    if (IsPlaneHandle(state.dragHandle)) {
        VECTOR u{}, v{}, n{};
        GetPlaneAxes(state.dragHandle, u, v, n);
        VECTOR hit{};
        if (IntersectRayPlane(state.dragStartPivot, n, ray, hit)) {
            const VECTOR raw = VSub(hit, state.dragStartPlaneHit);
            const float du = std::clamp(VDot(raw, u), -kMaxDragOffsetDelta, kMaxDragOffsetDelta);
            const float dv = std::clamp(VDot(raw, v), -kMaxDragOffsetDelta, kMaxDragOffsetDelta);
            delta = VAdd(VScale(u, du), VScale(v, dv));
        }
    }
    else {
        const VECTOR axisDir = GetAxisVector(state.dragHandle);
        float moveAmount = 0.0f;
        bool valid = false;
        if (!state.useScreenAxisFallback) {
            float curT = state.dragStartAxisT;
            if (ClosestParamOnAxis(state.dragStartPivot, axisDir, ray, curT)) {
                moveAmount = curT - state.dragStartAxisT;
                valid = true;
            }
        }
        else {
            const float dx = static_cast<float>(mouseX - state.dragStartMouseX);
            const float dy = static_cast<float>(mouseY - state.dragStartMouseY);
            moveAmount = (dx * state.screenAxisDirX + dy * state.screenAxisDirY) * state.screenWorldPerPx;
            valid = true;
        }
        if (valid) {
            moveAmount = std::clamp(moveAmount, -kMaxDragOffsetDelta, kMaxDragOffsetDelta);
            delta = VScale(axisDir, moveAmount);
        }
    }

    state.dragCurrentDelta = delta;
    ModelPlacementTransform next = state.dragStartTransform;
    next.offsetX += delta.x;
    next.offsetY += delta.y;
    next.offsetZ += delta.z;
    outTransform = ModelPlacement::Sanitize(next);
    return true;
}

const char* HandleToDisplayName(ModelGizmoHandle handle) {
    switch (handle) {
        case ModelGizmoHandle::AxisX:   return "X軸";
        case ModelGizmoHandle::AxisY:   return "Y軸";
        case ModelGizmoHandle::AxisZ:   return "Z軸";
        case ModelGizmoHandle::PlaneXY: return "XY平面";
        case ModelGizmoHandle::PlaneYZ: return "YZ平面";
        case ModelGizmoHandle::PlaneXZ: return "XZ平面";
        default:                        return "";
    }
}

} // namespace ModelTransformGizmo
} // namespace Core3D

