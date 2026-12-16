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

void GetPlaneAxes(ModelGizmoHandle plane, Vec3& outU, Vec3& outV, Vec3& outNormal) {
    switch (plane) {
        case ModelGizmoHandle::PlaneXY:
            outU = Vec3(1.0f, 0.0f, 0.0f);
            outV = Vec3(0.0f, 1.0f, 0.0f);
            outNormal = Vec3(0.0f, 0.0f, 1.0f);
            return;
        case ModelGizmoHandle::PlaneYZ:
            outU = Vec3(0.0f, 1.0f, 0.0f);
            outV = Vec3(0.0f, 0.0f, 1.0f);
            outNormal = Vec3(1.0f, 0.0f, 0.0f);
            return;
        case ModelGizmoHandle::PlaneXZ:
        default:
            outU = Vec3(1.0f, 0.0f, 0.0f);
            outV = Vec3(0.0f, 0.0f, 1.0f);
            outNormal = Vec3(0.0f, 1.0f, 0.0f);
            return;
    }
}

bool IsPlaneHandle(ModelGizmoHandle h) {
    return h == ModelGizmoHandle::PlaneXY ||
        h == ModelGizmoHandle::PlaneYZ ||
        h == ModelGizmoHandle::PlaneXZ;
}

bool ClosestParamOnAxis(const Vec3& axisOrigin, const Vec3& axisDir, const Ray3D& ray, float& outT) {
    const Vec3 w0 = axisOrigin - ray.origin;
    const float b = glm::dot(axisDir, ray.direction);
    const float denom = 1.0f - b * b;
    if (denom < 0.025f) {
        return false;
    }
    const float d = glm::dot(axisDir, w0);
    const float e = glm::dot(ray.direction, w0);
    const float t = (b * e - d) / denom;
    const float s = e + t * b;
    if (s <= 0.01f) {
        return false;
    }
    outT = t;
    return true;
}

bool IntersectRayPlane(const Vec3& planeOrigin, const Vec3& planeNormal, const Ray3D& ray, Vec3& outHit) {
    const float denom = glm::dot(ray.direction, planeNormal);
    if (std::fabs(denom) < 0.05f) {
        return false;
    }
    const float s = glm::dot(planeOrigin - ray.origin, planeNormal) / denom;
    if (s <= 0.01f) {
        return false;
    }
    outHit = ray.origin + ray.direction * s;
    return true;
}

ModelGizmoHandle HitTestTranslate(
    const Camera3D& camera, const Vec3& pivot, float scale, int mouseX, int mouseY) {

    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);

    constexpr ModelGizmoHandle kAxes[3] = {
        ModelGizmoHandle::AxisX, ModelGizmoHandle::AxisY, ModelGizmoHandle::AxisZ
    };
    ModelGizmoHandle bestAxis = ModelGizmoHandle::None;
    float bestDistSq = kAxisHitThresholdPx * kAxisHitThresholdPx;
    float bestDepth = (std::numeric_limits<float>::max)();

    for (ModelGizmoHandle axis : kAxes) {
        const Vec3 dir = GetAxisVector(axis);
        const Vec3 s0 = camera.ProjectWorldToScreen(pivot + dir * (scale * 0.12f));
        const Vec3 s1 = camera.ProjectWorldToScreen(pivot + dir * (scale * 1.14f));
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
        Vec3 u{}, v{}, n{};
        GetPlaneAxes(plane, u, v, n);
        const Vec3 p0 = camera.ProjectWorldToScreen(pivot + u * a + v * a);
        const Vec3 p1 = camera.ProjectWorldToScreen(pivot + u * b + v * a);
        const Vec3 p2 = camera.ProjectWorldToScreen(pivot + u * b + v * b);
        const Vec3 p3 = camera.ProjectWorldToScreen(pivot + u * a + v * b);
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

float ComputeGizmoScale(const Vec3& boundsMin, const Vec3& boundsMax, bool hasBounds) {
    if (!hasBounds) {
        return 0.78f;
    }
    const Vec3 sz = boundsMax - boundsMin;
    const float halfDiag = 0.5f * VecLength(sz);
    return std::clamp(halfDiag * 1.15f + 0.18f, 0.65f, 3.2f);
}

Vec3 GetAxisVector(ModelGizmoHandle handle) {
    switch (handle) {
        case ModelGizmoHandle::AxisX: return Vec3(1.0f, 0.0f, 0.0f);
        case ModelGizmoHandle::AxisY: return Vec3(0.0f, 1.0f, 0.0f);
        case ModelGizmoHandle::AxisZ: return Vec3(0.0f, 0.0f, 1.0f);
        default: return Vec3(0.0f, 0.0f, 0.0f);
    }
}

void GetRotateAxisBasis(ModelGizmoHandle handle, Vec3& outU, Vec3& outV) {
    switch (handle) {
        case ModelGizmoHandle::AxisX:
            outU = Vec3(0.0f, 1.0f, 0.0f);
            outV = Vec3(0.0f, 0.0f, 1.0f);
            return;
        case ModelGizmoHandle::AxisY:
            outU = Vec3(0.0f, 0.0f, 1.0f);
            outV = Vec3(1.0f, 0.0f, 0.0f);
            return;
        case ModelGizmoHandle::AxisZ:
        default:
            outU = Vec3(1.0f, 0.0f, 0.0f);
            outV = Vec3(0.0f, 1.0f, 0.0f);
            return;
    }
}

ModelGizmoHandle HitTest(
    const Camera3D& camera, ModelGizmoMode mode, const Vec3& pivot, float gizmoScale,
    int mouseX, int mouseY, float* outHitAngle) {

    if (mode == ModelGizmoMode::Translate) {
        return HitTestTranslate(camera, pivot, gizmoScale, mouseX, mouseY);
    }
    if (mode == ModelGizmoMode::Rotate) {
        return Detail::HitTestRotate(camera, pivot, gizmoScale, mouseX, mouseY, outHitAngle);
    }
    return ModelGizmoHandle::None;
}

void BeginDrag(
    ModelTransformGizmoState& state,
    ModelGizmoHandle handle,
    const ModelPlacementTransform& currentTransform,
    const Vec3& pivot,
    const Vec3& srcLocalCenter,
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
    state.dragCurrentDelta = Vec3(0.0f, 0.0f, 0.0f);
    state.dragAccumulatedRad = 0.0f;
    state.dragStartMouseX = mouseX;
    state.dragStartMouseY = mouseY;

    if (state.mode == ModelGizmoMode::Rotate) {
        Detail::BeginRotateDrag(state, camera, handle, pivot, gizmoScale, mouseX, mouseY, hitAngle);
        return;
    }

    if (state.mode == ModelGizmoMode::Translate) {
        const Ray3D ray = camera.ScreenToRay(mouseX, mouseY);
        if (IsPlaneHandle(handle)) {
            Vec3 u{}, v{}, n{};
            GetPlaneAxes(handle, u, v, n);
            state.useScreenAxisFallback = false;
            if (!IntersectRayPlane(pivot, n, ray, state.dragStartPlaneHit)) {
                state.dragStartPlaneHit = pivot;
            }
            return;
        }
        const Vec3 axisDir = GetAxisVector(handle);
        if (ClosestParamOnAxis(pivot, axisDir, ray, state.dragStartAxisT)) {
            state.useScreenAxisFallback = false;
            return;
        }
        state.useScreenAxisFallback = true;
        const Vec3 s0 = camera.ProjectWorldToScreen(pivot);
        const Vec3 s1 = camera.ProjectWorldToScreen(pivot + axisDir * gizmoScale);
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
        return Detail::UpdateRotateDrag(state, camera, gizmoScale, mouseX, mouseY, outTransform);
    }
    if (state.mode != ModelGizmoMode::Translate) {
        return false;
    }

    const Ray3D ray = camera.ScreenToRay(mouseX, mouseY);
    Vec3 delta = state.dragCurrentDelta;

    if (IsPlaneHandle(state.dragHandle)) {
        Vec3 u{}, v{}, n{};
        GetPlaneAxes(state.dragHandle, u, v, n);
        Vec3 hit{};
        if (IntersectRayPlane(state.dragStartPivot, n, ray, hit)) {
            const Vec3 raw = hit - state.dragStartPlaneHit;
            const float du = std::clamp(glm::dot(raw, u), -kMaxDragOffsetDelta, kMaxDragOffsetDelta);
            const float dv = std::clamp(glm::dot(raw, v), -kMaxDragOffsetDelta, kMaxDragOffsetDelta);
            delta = u * du + v * dv;
        }
    }
    else {
        const Vec3 axisDir = GetAxisVector(state.dragHandle);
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
            delta = axisDir * moveAmount;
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
