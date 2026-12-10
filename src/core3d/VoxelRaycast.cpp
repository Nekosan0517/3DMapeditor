#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRaycast.h"

#include "core3d/VoxelTransform.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Core3D {

namespace {

constexpr double kDdaInf = (std::numeric_limits<double>::max)();

struct DdaState {
    int cell[3]{};
    int step[3]{};
    double tMax[3]{};
    double tDelta[3]{};
    double tLimit = 0.0;
    int maxSteps = 0;
};

bool IntersectRayAABB(
    const Ray3D& ray, const VECTOR& boxMin, const VECTOR& boxMax,
    float& outTMin, float& outTMax, VoxelCoord& outNormal) {

    float tMin = 0.0f, tMax = (std::numeric_limits<float>::max)();
    VoxelCoord hitNormal{ 0, 0, 0 };
    const float origins[3] = { ray.origin.x, ray.origin.y, ray.origin.z };
    const float dirs[3]    = { ray.direction.x, ray.direction.y, ray.direction.z };
    const float bMin[3]    = { boxMin.x, boxMin.y, boxMin.z };
    const float bMax[3]    = { boxMax.x, boxMax.y, boxMax.z };

    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(dirs[axis]) < 1e-6f) {
            if (origins[axis] < bMin[axis] || origins[axis] > bMax[axis]) return false;
            continue;
        }
        const float invD = 1.0f / dirs[axis];
        float t1 = (bMin[axis] - origins[axis]) * invD;
        float t2 = (bMax[axis] - origins[axis]) * invD;
        int normalSign = -1;
        if (t1 > t2) { std::swap(t1, t2); normalSign = 1; }
        if (t1 > tMin) {
            tMin = t1;
            hitNormal = { axis == 0 ? normalSign : 0, axis == 1 ? normalSign : 0, axis == 2 ? normalSign : 0 };
        }
        tMax = (std::min)(tMax, t2);
        if (tMin > tMax) return false;
    }

    outTMin = tMin;
    outTMax = tMax;
    outNormal = hitNormal;
    return true;
}

VoxelRaycastHit MakeRaycastHit(const VoxelCoord& hitCoord, const VoxelCoord& hitNormal, float distance) {
    return VoxelRaycastHit{ hitCoord, hitCoord + hitNormal, hitNormal, distance };
}

DdaState InitDdaState(
    const Ray3D& ray, const VoxelCoord& minC, const VoxelCoord& maxC,
    float voxelSize, float tEnterF, float tExitF) {

    const double ds = static_cast<double>(voxelSize), invS = 1.0 / ds;
    const double tEnter = static_cast<double>(tEnterF), tExit = static_cast<double>(tExitF);
    const double g0[3] = { ray.origin.x * invS + 0.5, ray.origin.y * invS + 0.5, ray.origin.z * invS + 0.5 };
    const double gd[3] = { ray.direction.x * invS, ray.direction.y * invS, ray.direction.z * invS };
    const double eps = (std::min)(1e-5 * ds, (tExit - tEnter) * 0.5);
    const double tSample = tEnter + (eps > 0.0 ? eps : 0.0);
    const int minA[3] = { minC.x, minC.y, minC.z }, maxA[3] = { maxC.x, maxC.y, maxC.z };

    DdaState st{};
    for (int axis = 0; axis < 3; ++axis) {
        st.cell[axis] = std::clamp(static_cast<int>(std::floor(g0[axis] + gd[axis] * tSample)), minA[axis], maxA[axis]);
        if (std::fabs(gd[axis]) < 1e-9) {
            st.tMax[axis] = kDdaInf;
            st.tDelta[axis] = kDdaInf;
        }
        else if (gd[axis] > 0.0) {
            st.step[axis] = 1;
            st.tDelta[axis] = 1.0 / gd[axis];
            st.tMax[axis] = (static_cast<double>(st.cell[axis] + 1) - g0[axis]) / gd[axis];
        }
        else {
            st.step[axis] = -1;
            st.tDelta[axis] = -1.0 / gd[axis];
            st.tMax[axis] = (static_cast<double>(st.cell[axis]) - g0[axis]) / gd[axis];
        }
    }

    st.maxSteps = (maxC.x - minC.x + 1) + (maxC.y - minC.y + 1) + (maxC.z - minC.z + 1) + 4;
    st.tLimit = tExit + 1e-4 * ds;
    return st;
}

bool StepDda(DdaState& st, const VoxelCoord& minC, const VoxelCoord& maxC, int& outAxis, double& outTHit) {
    outAxis = (st.tMax[0] < st.tMax[1]) ? ((st.tMax[0] < st.tMax[2]) ? 0 : 2)
                                        : ((st.tMax[1] < st.tMax[2]) ? 1 : 2);
    outTHit = st.tMax[outAxis];
    if (outTHit > st.tLimit || outTHit >= kDdaInf * 0.5) return false;

    st.cell[outAxis] += st.step[outAxis];
    st.tMax[outAxis] += st.tDelta[outAxis];
    return st.cell[0] >= minC.x && st.cell[0] <= maxC.x &&
           st.cell[1] >= minC.y && st.cell[1] <= maxC.y &&
           st.cell[2] >= minC.z && st.cell[2] <= maxC.z;
}

} // namespace

std::optional<VoxelRaycastHit> RaycastVoxelMap(
    const Ray3D& ray, const VoxelMap& map, std::optional<int> minLayerY) {

    VoxelCoord minC{}, maxC{};
    if (!map.TryGetCoordBounds(minC, maxC)) return std::nullopt;
    if (minLayerY) {
        minC.y = (std::max)(minC.y, *minLayerY);
        if (minC.y > maxC.y) return std::nullopt;
    }

    const float s = map.GetVoxelSize();
    VECTOR boxMin{}, boxMax{};
    BoundsToWorldAABB(VoxelBounds{ minC, maxC }, s, s * 0.5f, boxMin, boxMax);

    float tEnterF = 0.0f, tExitF = 0.0f;
    VoxelCoord entryNormal{};
    if (!IntersectRayAABB(ray, boxMin, boxMax, tEnterF, tExitF, entryNormal)) return std::nullopt;

    DdaState st = InitDdaState(ray, minC, maxC, s, tEnterF, tExitF);
    if (tEnterF > 0.0f && !entryNormal.IsZero()) {
        const VoxelCoord startCoord{ st.cell[0], st.cell[1], st.cell[2] };
        if (map.HasBlock(startCoord)) return MakeRaycastHit(startCoord, entryNormal, tEnterF);
    }

    for (int i = 0; i < st.maxSteps; ++i) {
        int axis = 0;
        double tHit = 0.0;
        if (!StepDda(st, minC, maxC, axis, tHit)) break;
        const VoxelCoord cur{ st.cell[0], st.cell[1], st.cell[2] };
        if (map.HasBlock(cur)) {
            const VoxelCoord normal{ axis == 0 ? -st.step[0] : 0, axis == 1 ? -st.step[1] : 0, axis == 2 ? -st.step[2] : 0 };
            return MakeRaycastHit(cur, normal, static_cast<float>(tHit));
        }
    }
    return std::nullopt;
}

std::optional<VoxelCoord> RaycastEditPlane(const Ray3D& ray, int activeLayerY, float voxelSize, int maxGridExtent) {
    return RaycastHorizontalPlaneAtOrigin(ray, VoxelCoord{ 0, activeLayerY, 0 }, voxelSize, maxGridExtent);
}

std::optional<VoxelCoord> RaycastHorizontalPlaneAtOrigin(
    const Ray3D& ray, const VoxelCoord& origin, float voxelSize, int maxGridExtent) {

    if (std::fabs(ray.direction.y) < 1e-5f) return std::nullopt;
    const float planeY = (static_cast<float>(origin.y) - 0.5f) * voxelSize;
    const float t = (planeY - ray.origin.y) / ray.direction.y;
    if (t < 0.0f) return std::nullopt;

    const int gridX = static_cast<int>(std::lround((ray.origin.x + ray.direction.x * t) / voxelSize));
    const int gridZ = static_cast<int>(std::lround((ray.origin.z + ray.direction.z * t) / voxelSize));
    if (std::abs(gridX - origin.x) > maxGridExtent || std::abs(gridZ - origin.z) > maxGridExtent) {
        return std::nullopt;
    }
    return VoxelCoord{ gridX, origin.y, gridZ };
}

bool ShouldUseXYVerticalPlane(const Camera3D& camera) {
    const VECTOR pos = camera.GetPosition(), target = camera.GetTarget();
    return std::fabs(target.z - pos.z) >= std::fabs(target.x - pos.x);
}

std::optional<int> RaycastVerticalHeight(
    const Ray3D& ray, const VoxelCoord& origin, const VoxelCoord& planeEnd,
    bool useXYPlane, float voxelSize, int maxVerticalExtent) {

    const float rayOriginAxis = useXYPlane ? ray.origin.z : ray.origin.x;
    const float rayDirAxis = useXYPlane ? ray.direction.z : ray.direction.x;
    if (std::fabs(rayDirAxis) < 1e-5f) return std::nullopt;

    const int originAxis = useXYPlane ? origin.z : origin.x;
    const int endAxis = useXYPlane ? planeEnd.z : planeEnd.x;
    const float planeCoord = (static_cast<float>(originAxis) + ((endAxis >= originAxis) ? -0.5f : 0.5f)) * voxelSize;
    const float t = (planeCoord - rayOriginAxis) / rayDirAxis;
    if (t < 0.0f) return std::nullopt;

    const int gridY = static_cast<int>(std::lround((ray.origin.y + ray.direction.y * t) / voxelSize));
    return std::clamp(gridY, origin.y - maxVerticalExtent, origin.y + maxVerticalExtent);
}

} // namespace Core3D
