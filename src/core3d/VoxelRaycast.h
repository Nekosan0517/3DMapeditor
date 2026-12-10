#pragma once

#include "core3d/Camera3D.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelTypes.h"
#include <optional>

namespace Core3D {

struct VoxelRaycastHit {
    VoxelCoord hitCoord{};
    VoxelCoord adjacentCoord{};
    VoxelCoord hitNormal{};
    float distance = 0.0f;
};

// Pure raycast utilities decoupled from Camera3D for easy testing or algorithm swaps (e.g. DDA).
// When minLayerY is specified, blocks below *minLayerY are ignored so rays never penetrate below the active layer.
std::optional<VoxelRaycastHit> RaycastVoxelMap(
    const Ray3D& ray,
    const VoxelMap& map,
    std::optional<int> minLayerY = std::nullopt);

std::optional<VoxelCoord> RaycastEditPlane(
    const Ray3D& ray,
    int activeLayerY,
    float voxelSize,
    int maxGridExtent);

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
