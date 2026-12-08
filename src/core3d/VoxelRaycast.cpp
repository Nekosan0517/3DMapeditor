#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/Camera3D.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Core3D {

namespace {

bool IntersectRayAABB(
    const Ray3D& ray,
    const VECTOR& boxMin,
    const VECTOR& boxMax,
    float& outTMin,
    float& outTMax,
    VoxelCoord& outNormal) {

    float tMin = 0.0f;
    float tMax = (std::numeric_limits<float>::max)();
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

        const float invD = 1.0f / dirs[axis];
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
        tMax = (std::min)(tMax, t2);
        if (tMin > tMax) {
            return false;
        }
    }

    outTMin = tMin;
    outTMax = tMax;
    outNormal = hitNormal;
    return true;
}

VoxelRaycastHit MakeRaycastHit(
    const VoxelCoord& hitCoord,
    const VoxelCoord& hitNormal,
    float distance) {
    VoxelRaycastHit hit{};
    hit.hitCoord = hitCoord;
    hit.adjacentCoord = hitCoord + hitNormal;
    hit.hitNormal = hitNormal;
    hit.distance = distance;
    return hit;
}

} // namespace

std::optional<VoxelRaycastHit> RaycastVoxelMap(
    const Ray3D& ray,
    const VoxelMap& map,
    std::optional<int> minLayerY) {

    VoxelCoord minC{}, maxC{};
    if (!map.TryGetCoordBounds(minC, maxC)) {
        return std::nullopt;
    }
    if (minLayerY) {
        minC.y = (std::max)(minC.y, *minLayerY);
        if (minC.y > maxC.y) {
            return std::nullopt;
        }
    }

    const float s = map.GetVoxelSize();
    const VECTOR boxMin = VGet(
        (static_cast<float>(minC.x) - 0.5f) * s,
        (static_cast<float>(minC.y) - 0.5f) * s,
        (static_cast<float>(minC.z) - 0.5f) * s);
    const VECTOR boxMax = VGet(
        (static_cast<float>(maxC.x) + 0.5f) * s,
        (static_cast<float>(maxC.y) + 0.5f) * s,
        (static_cast<float>(maxC.z) + 0.5f) * s);

    float tEnterF = 0.0f;
    float tExitF = 0.0f;
    VoxelCoord entryNormal{};
    if (!IntersectRayAABB(ray, boxMin, boxMax, tEnterF, tExitF, entryNormal)) {
        return std::nullopt;
    }

    const double ds = static_cast<double>(s);
    const double invS = 1.0 / ds;
    const double tEnter = static_cast<double>(tEnterF);
    const double tExit = static_cast<double>(tExitF);

    const double g0[3] = {
        static_cast<double>(ray.origin.x) * invS + 0.5,
        static_cast<double>(ray.origin.y) * invS + 0.5,
        static_cast<double>(ray.origin.z) * invS + 0.5
    };
    const double gd[3] = {
        static_cast<double>(ray.direction.x) * invS,
        static_cast<double>(ray.direction.y) * invS,
        static_cast<double>(ray.direction.z) * invS
    };

    const double eps = (std::min)(1e-5 * ds, (tExit - tEnter) * 0.5);
    const double tSample = tEnter + (eps > 0.0 ? eps : 0.0);
    int cell[3] = {
        std::clamp(static_cast<int>(std::floor(g0[0] + gd[0] * tSample)), minC.x, maxC.x),
        std::clamp(static_cast<int>(std::floor(g0[1] + gd[1] * tSample)), minC.y, maxC.y),
        std::clamp(static_cast<int>(std::floor(g0[2] + gd[2] * tSample)), minC.z, maxC.z)
    };

    if (tEnter > 0.0 && !entryNormal.IsZero()) {
        const VoxelCoord startCoord{ cell[0], cell[1], cell[2] };
        if (map.HasBlock(startCoord)) {
            return MakeRaycastHit(startCoord, entryNormal, tEnterF);
        }
    }

    int step[3] = { 0, 0, 0 };
    double tMax[3] = { 0.0, 0.0, 0.0 };
    double tDelta[3] = { 0.0, 0.0, 0.0 };
    const double kInf = (std::numeric_limits<double>::max)();

    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(gd[axis]) < 1e-9) {
            tMax[axis] = kInf;
            tDelta[axis] = kInf;
        }
        else if (gd[axis] > 0.0) {
            step[axis] = 1;
            tDelta[axis] = 1.0 / gd[axis];
            tMax[axis] = (static_cast<double>(cell[axis] + 1) - g0[axis]) / gd[axis];
        }
        else {
            step[axis] = -1;
            tDelta[axis] = -1.0 / gd[axis];
            tMax[axis] = (static_cast<double>(cell[axis]) - g0[axis]) / gd[axis];
        }
    }

    const int maxSteps =
        (maxC.x - minC.x + 1) + (maxC.y - minC.y + 1) + (maxC.z - minC.z + 1) + 4;
    const double tLimit = tExit + 1e-4 * ds;

    for (int i = 0; i < maxSteps; ++i) {
        const int axis = (tMax[0] < tMax[1]) ? ((tMax[0] < tMax[2]) ? 0 : 2)
                                             : ((tMax[1] < tMax[2]) ? 1 : 2);
        const double tHit = tMax[axis];
        if (tHit > tLimit || tHit >= kInf * 0.5) {
            break;
        }

        cell[axis] += step[axis];
        tMax[axis] += tDelta[axis];

        if (cell[0] < minC.x || cell[0] > maxC.x ||
            cell[1] < minC.y || cell[1] > maxC.y ||
            cell[2] < minC.z || cell[2] > maxC.z) {
            break;
        }

        const VoxelCoord cur{ cell[0], cell[1], cell[2] };
        if (map.HasBlock(cur)) {
            VoxelCoord normal{};
            if (axis == 0) normal.x = -step[0];
            if (axis == 1) normal.y = -step[1];
            if (axis == 2) normal.z = -step[2];
            return MakeRaycastHit(cur, normal, static_cast<float>(tHit));
        }
    }

    return std::nullopt;
}

std::optional<VoxelCoord> RaycastEditPlane(const Ray3D& ray, int activeLayerY, float voxelSize, int maxGridExtent) {
    return RaycastHorizontalPlaneAtOrigin(ray, VoxelCoord{ 0, activeLayerY, 0 }, voxelSize, maxGridExtent);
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

