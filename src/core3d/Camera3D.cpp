#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/Camera3D.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Core3D {

namespace {
constexpr float kMinPitch = -1.48f;
constexpr float kMaxPitch =  1.48f;
constexpr float kMinDistance = 2.0f;
constexpr float kMaxDistance = 120.0f;
constexpr float kOrbitSensitivity = 0.0065f;
constexpr float kPanSensitivity = 0.0018f;
constexpr float kZoomFactor = 0.88f;
constexpr float kFocusSmoothSpeed = 16.0f;
constexpr float kFocusSnapEpsilon = 0.005f;
constexpr float kMaxDeltaTime = 0.1f;

bool IntersectRayAABB(
    const Ray3D& ray,
    const VECTOR& boxMin,
    const VECTOR& boxMax,
    float& outT,
    VoxelCoord& outNormal) {

    float tMin = 0.0f;
    float tMax = std::numeric_limits<float>::max();
    VoxelCoord hitNormal{ 0, 0, 0 };

    const float origins[3] = { ray.origin.x, ray.origin.y, ray.origin.z };
    const float dirs[3]    = { ray.direction.x, ray.direction.y, ray.direction.z };
    const float bMin[3]    = { boxMin.x, boxMin.y, boxMin.z };
    const float bMax[3]    = { boxMax.x, boxMax.y, boxMax.z };

    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(dirs[axis]) < 1e-6f) {
            if (origins[axis] < bMin[axis] || origins[axis] > bMax[axis]) {
                return false;
            }
            continue;
        }

        float invD = 1.0f / dirs[axis];
        float t1 = (bMin[axis] - origins[axis]) * invD;
        float t2 = (bMax[axis] - origins[axis]) * invD;
        int normalSign = -1;

        if (t1 > t2) {
            std::swap(t1, t2);
            normalSign = 1;
        }

        if (t1 > tMin) {
            tMin = t1;
            hitNormal = { 0, 0, 0 };
            if (axis == 0) hitNormal.x = normalSign;
            if (axis == 1) hitNormal.y = normalSign;
            if (axis == 2) hitNormal.z = normalSign;
        }
        tMax = std::min(tMax, t2);
        if (tMin > tMax) {
            return false;
        }
    }

    outT = tMin;
    outNormal = hitNormal;
    return true;
}
} // namespace

Camera3D::Camera3D() {
    Reset();
}

void Camera3D::Reset() {
    m_target = VGet(0.0f, 0.0f, 0.0f);
    m_focusTarget.reset();
    m_yaw = -0.785398f;
    m_pitch = 0.610865f;
    m_distance = 18.0f;
}

void Camera3D::FocusOn(const VECTOR& newTarget) {
    VECTOR diff = VSub(newTarget, m_target);
    if (VSize(diff) <= kFocusSnapEpsilon) {
        m_target = newTarget;
        m_focusTarget.reset();
        return;
    }
    m_focusTarget = newTarget;
}

void Camera3D::UpdateFocusTransition(float dt) {
    if (!m_focusTarget) {
        return;
    }

    VECTOR diff = VSub(*m_focusTarget, m_target);
    if (VSize(diff) <= kFocusSnapEpsilon) {
        m_target = *m_focusTarget;
        m_focusTarget.reset();
        return;
    }

    const float alpha = 1.0f - std::exp(-kFocusSmoothSpeed * dt);
    m_target = VAdd(m_target, VScale(diff, alpha));
}

void Camera3D::Update(bool allowInput) {
    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_hasLastUpdateTime) {
        dt = std::chrono::duration<float>(now - m_lastUpdateTime).count();
        dt = std::clamp(dt, 0.0f, kMaxDeltaTime);
    }
    m_lastUpdateTime = now;
    m_hasLastUpdateTime = true;

    int mouseX = 0;
    int mouseY = 0;
    GetMousePoint(&mouseX, &mouseY);

    if (!m_hasPrevMouse) {
        m_prevMouseX = mouseX;
        m_prevMouseY = mouseY;
        m_hasPrevMouse = true;
    }

    int dx = mouseX - m_prevMouseX;
    int dy = mouseY - m_prevMouseY;
    m_prevMouseX = mouseX;
    m_prevMouseY = mouseY;

    if (!allowInput) {
        // Consume wheel delta while hovering UI so it does not leak later.
        GetMouseWheelRotVol();
        UpdateFocusTransition(dt);
        return;
    }

    int mouseButtons = GetMouseInput();

    // Right drag: orbit rotation (yaw inverted horizontally for natural camera feel)
    if ((mouseButtons & MOUSE_INPUT_RIGHT) != 0) {
        m_yaw -= static_cast<float>(dx) * kOrbitSensitivity;
        m_pitch += static_cast<float>(dy) * kOrbitSensitivity;
        m_pitch = std::clamp(m_pitch, kMinPitch, kMaxPitch);
    }

    // Middle drag: pan target along camera right & up axes
    if ((mouseButtons & MOUSE_INPUT_MIDDLE) != 0) {
        m_focusTarget.reset();
        VECTOR pos = GetPosition();
        VECTOR forward = VNorm(VSub(m_target, pos));
        VECTOR worldUp = VGet(0.0f, 1.0f, 0.0f);
        VECTOR right = VNorm(VCross(worldUp, forward));
        VECTOR up = VNorm(VCross(forward, right));

        float panScale = m_distance * kPanSensitivity;
        m_target = VAdd(m_target, VScale(right, -static_cast<float>(dx) * panScale));
        m_target = VAdd(m_target, VScale(up, static_cast<float>(dy) * panScale));
    }

    // Mouse wheel: zoom
    int wheel = GetMouseWheelRotVol();
    if (wheel != 0) {
        float scale = std::pow(kZoomFactor, static_cast<float>(wheel));
        m_distance = std::clamp(m_distance * scale, kMinDistance, kMaxDistance);
    }

    UpdateFocusTransition(dt);
}

VECTOR Camera3D::GetPosition() const {
    float cosPitch = std::cos(m_pitch);
    float sinPitch = std::sin(m_pitch);
    float cosYaw = std::cos(m_yaw);
    float sinYaw = std::sin(m_yaw);

    VECTOR offset = VGet(
        m_distance * cosPitch * sinYaw,
        m_distance * sinPitch,
        -m_distance * cosPitch * cosYaw);
    return VAdd(m_target, offset);
}

void Camera3D::ApplyToDxLib() const {
    SetCameraNearFar(0.1f, 500.0f);
    SetCameraPositionAndTarget_UpVecY(GetPosition(), m_target);
}

Ray3D Camera3D::ScreenToRay(int screenX, int screenY) const {
    VECTOR nearPos = ConvScreenPosToWorldPos(VGet(static_cast<float>(screenX), static_cast<float>(screenY), 0.0f));
    VECTOR farPos  = ConvScreenPosToWorldPos(VGet(static_cast<float>(screenX), static_cast<float>(screenY), 1.0f));
    VECTOR dir = VSub(farPos, nearPos);
    float len = VSize(dir);
    if (len > 1e-6f) {
        dir = VScale(dir, 1.0f / len);
    }
    else {
        dir = VGet(0.0f, 0.0f, 1.0f);
    }
    return Ray3D{ nearPos, dir };
}

std::optional<VoxelRaycastHit> RaycastVoxelMap(
    const Ray3D& ray,
    const VoxelMap& map,
    std::optional<int> minLayerY) {
    const float s = map.GetVoxelSize();
    const float half = s * 0.5f;

    std::optional<VoxelRaycastHit> closestHit;
    float bestT = std::numeric_limits<float>::max();

    for (const auto& block : map.GetAllBlocks()) {
        if (minLayerY && block.coord.y < *minLayerY) {
            continue;
        }
        VECTOR center = VGet(
            static_cast<float>(block.coord.x) * s,
            static_cast<float>(block.coord.y) * s,
            static_cast<float>(block.coord.z) * s);
        VECTOR bMin = VGet(center.x - half, center.y - half, center.z - half);
        VECTOR bMax = VGet(center.x + half, center.y + half, center.z + half);

        float t = 0.0f;
        VoxelCoord normal{};
        if (IntersectRayAABB(ray, bMin, bMax, t, normal) && t < bestT &&
            (normal.x != 0 || normal.y != 0 || normal.z != 0)) {
            bestT = t;
            VoxelRaycastHit hit;
            hit.hitCoord = block.coord;
            hit.hitNormal = normal;
            hit.adjacentCoord = {
                block.coord.x + normal.x,
                block.coord.y + normal.y,
                block.coord.z + normal.z
            };
            hit.distance = t;
            closestHit = hit;
        }
    }

    return closestHit;
}

std::optional<VoxelCoord> RaycastEditPlane(const Ray3D& ray, int activeLayerY, float voxelSize, int maxGridExtent) {
    if (std::fabs(ray.direction.y) < 1e-5f) {
        return std::nullopt;
    }

    // Bottom face of voxels on activeLayerY sits on the edit grid plane.
    float planeY = (static_cast<float>(activeLayerY) - 0.5f) * voxelSize;
    float t = (planeY - ray.origin.y) / ray.direction.y;
    if (t < 0.0f) {
        return std::nullopt;
    }

    float hitX = ray.origin.x + ray.direction.x * t;
    float hitZ = ray.origin.z + ray.direction.z * t;

    int gridX = static_cast<int>(std::lround(hitX / voxelSize));
    int gridZ = static_cast<int>(std::lround(hitZ / voxelSize));

    // Reject hits outside the bounded edit grid so blocks cannot be placed at infinity.
    if (std::abs(gridX) > maxGridExtent || std::abs(gridZ) > maxGridExtent) {
        return std::nullopt;
    }

    return VoxelCoord{ gridX, activeLayerY, gridZ };
}

std::optional<VoxelCoord> RaycastHorizontalPlaneAtOrigin(
    const Ray3D& ray,
    const VoxelCoord& origin,
    float voxelSize,
    int maxGridExtent) {

    if (std::fabs(ray.direction.y) < 1e-5f) {
        return std::nullopt;
    }

    const float planeY = (static_cast<float>(origin.y) - 0.5f) * voxelSize;
    const float t = (planeY - ray.origin.y) / ray.direction.y;
    if (t < 0.0f) {
        return std::nullopt;
    }

    const float hitX = ray.origin.x + ray.direction.x * t;
    const float hitZ = ray.origin.z + ray.direction.z * t;

    const int gridX = static_cast<int>(std::lround(hitX / voxelSize));
    const int gridZ = static_cast<int>(std::lround(hitZ / voxelSize));

    if (std::abs(gridX - origin.x) > maxGridExtent || std::abs(gridZ - origin.z) > maxGridExtent) {
        return std::nullopt;
    }

    return VoxelCoord{ gridX, origin.y, gridZ };
}

bool ShouldUseXYVerticalPlane(const Camera3D& camera) {
    const VECTOR pos = camera.GetPosition();
    const VECTOR target = camera.GetTarget();
    const float dx = target.x - pos.x;
    const float dz = target.z - pos.z;
    return std::fabs(dz) >= std::fabs(dx);
}

std::optional<int> RaycastVerticalHeight(
    const Ray3D& ray,
    const VoxelCoord& origin,
    const VoxelCoord& planeEnd,
    bool useXYPlane,
    float voxelSize,
    int maxVerticalExtent) {

    float t = -1.0f;
    if (useXYPlane) {
        if (std::fabs(ray.direction.z) < 1e-5f) {
            return std::nullopt;
        }
        const float side = (planeEnd.z >= origin.z) ? -0.5f : 0.5f;
        const float planeZ = (static_cast<float>(origin.z) + side) * voxelSize;
        t = (planeZ - ray.origin.z) / ray.direction.z;
    }
    else {
        if (std::fabs(ray.direction.x) < 1e-5f) {
            return std::nullopt;
        }
        const float side = (planeEnd.x >= origin.x) ? -0.5f : 0.5f;
        const float planeX = (static_cast<float>(origin.x) + side) * voxelSize;
        t = (planeX - ray.origin.x) / ray.direction.x;
    }

    if (t < 0.0f) {
        return std::nullopt;
    }

    const float hitY = ray.origin.y + ray.direction.y * t;
    const int gridY = static_cast<int>(std::lround(hitY / voxelSize));
    return std::clamp(gridY, origin.y - maxVerticalExtent, origin.y + maxVerticalExtent);
}

} // namespace Core3D
