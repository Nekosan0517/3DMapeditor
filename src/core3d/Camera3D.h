#pragma once

#include "DxLib.h"
#include "core3d/VoxelMap.h"
#include <chrono>
#include <optional>

namespace Core3D {

struct Ray3D {
    VECTOR origin{ 0.0f, 0.0f, 0.0f };
    VECTOR direction{ 0.0f, 0.0f, 1.0f };
};

struct VoxelRaycastHit {
    VoxelCoord hitCoord{};
    VoxelCoord adjacentCoord{};
    VoxelCoord hitNormal{};
    float distance = 0.0f;
};

// Orbit camera for 3D voxel editing (right-drag orbit, middle-drag pan, wheel zoom).
class Camera3D {
public:
    Camera3D();

    void Reset();
    void ResetTo(const VECTOR& target, float distance);
    void FocusOn(const VECTOR& newTarget);
    void Update(bool allowInput);
    void ApplyToDxLib() const;

    VECTOR GetPosition() const;
    VECTOR GetTarget() const { return m_target; }
    float GetDistance() const { return m_distance; }
    float GetYaw() const { return m_yaw; }
    float GetPitch() const { return m_pitch; }

    // Generates a 3D world ray from screen coordinates (call after ApplyToDxLib).
    Ray3D ScreenToRay(int screenX, int screenY) const;

private:
    void UpdateFocusTransition(float dt);

    VECTOR m_target{ 0.0f, 0.0f, 0.0f };
    std::optional<VECTOR> m_focusTarget;
    float m_yaw = -0.785398f;   // -45 deg
    float m_pitch = 0.610865f;  // ~35 deg
    float m_distance = 18.0f;

    std::chrono::steady_clock::time_point m_lastUpdateTime{};
    bool m_hasLastUpdateTime = false;

    int m_prevMouseX = 0;
    int m_prevMouseY = 0;
    bool m_hasPrevMouse = false;
};

// Pure raycast utilities decoupled from Camera3D for easy testing or algorithm swaps (e.g. DDA).
// When minLayerY is specified, blocks below *minLayerY are ignored so rays never penetrate below the active layer.
std::optional<VoxelRaycastHit> RaycastVoxelMap(
    const Ray3D& ray,
    const VoxelMap& map,
    std::optional<int> minLayerY = std::nullopt);
std::optional<VoxelCoord> RaycastEditPlane(const Ray3D& ray, int activeLayerY, float voxelSize, int maxGridExtent);
std::optional<VoxelCoord> RaycastHorizontalPlaneAtOrigin(
    const Ray3D& ray,
    const VoxelCoord& origin,
    float voxelSize,
    int maxGridExtent);
bool ShouldUseXYVerticalPlane(const Camera3D& camera);
std::optional<int> RaycastVerticalHeight(
    const Ray3D& ray,
    const VoxelCoord& origin,
    const VoxelCoord& planeEnd,
    bool useXYPlane,
    float voxelSize,
    int maxVerticalExtent);

} // namespace Core3D
