#pragma once

#include "DxLib.h"
#include "core3d/VoxelBounds.h"
#include "core3d/VoxelFootprint.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTypes.h"

namespace Core3D {

inline VECTOR VoxelToWorldCenter(const VoxelCoord& coord, float voxelSize) {
    return VGet(
        static_cast<float>(coord.x) * voxelSize,
        static_cast<float>(coord.y) * voxelSize,
        static_cast<float>(coord.z) * voxelSize);
}

// Computes world-space AABB around a voxel center (writes only to outMin/outMax).
inline void MakeVoxelWorldAABB(
    const VoxelCoord& coord,
    float voxelSize,
    float halfExtent,
    VECTOR& outMin,
    VECTOR& outMax) {
    const VECTOR center = VoxelToWorldCenter(coord, voxelSize);
    outMin = VGet(center.x - halfExtent, center.y - halfExtent, center.z - halfExtent);
    outMax = VGet(center.x + halfExtent, center.y + halfExtent, center.z + halfExtent);
}

inline VECTOR BoundsToWorldCenter(const VoxelBounds& bounds, float voxelSize) {
    return VGet(
        static_cast<float>(bounds.min.x + bounds.max.x) * 0.5f * voxelSize,
        static_cast<float>(bounds.min.y + bounds.max.y) * 0.5f * voxelSize,
        static_cast<float>(bounds.min.z + bounds.max.z) * 0.5f * voxelSize);
}

// Computes world-space AABB covering inclusive integer bounds padded by padHalfExtent on each side.
inline void BoundsToWorldAABB(
    const VoxelBounds& bounds,
    float voxelSize,
    float padHalfExtent,
    VECTOR& outMin,
    VECTOR& outMax) {
    outMin = VGet(
        static_cast<float>(bounds.min.x) * voxelSize - padHalfExtent,
        static_cast<float>(bounds.min.y) * voxelSize - padHalfExtent,
        static_cast<float>(bounds.min.z) * voxelSize - padHalfExtent);
    outMax = VGet(
        static_cast<float>(bounds.max.x) * voxelSize + padHalfExtent,
        static_cast<float>(bounds.max.y) * voxelSize + padHalfExtent,
        static_cast<float>(bounds.max.z) * voxelSize + padHalfExtent);
}

// Builds an exact DxLib left-handed row-vector world matrix from the integer orientation basis.
// Row0 = local +X (right = up x forward), Row1 = local +Y (up), Row2 = local +Z (forward), Row3 = center.
inline MATRIX GetVoxelWorldMatrix(
    const VoxelCoord& coord,
    float voxelSize,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn) {

    const BlockOrientationBasis basis = OrientationToBasis(facing, quarterTurn);
    const VoxelCoord right = basis.Right();
    const VECTOR center = VoxelToWorldCenter(coord, voxelSize);

    MATRIX m = MGetIdent();
    m.m[0][0] = static_cast<float>(right.x);
    m.m[0][1] = static_cast<float>(right.y);
    m.m[0][2] = static_cast<float>(right.z);
    m.m[1][0] = static_cast<float>(basis.up.x);
    m.m[1][1] = static_cast<float>(basis.up.y);
    m.m[1][2] = static_cast<float>(basis.up.z);
    m.m[2][0] = static_cast<float>(basis.forward.x);
    m.m[2][1] = static_cast<float>(basis.forward.y);
    m.m[2][2] = static_cast<float>(basis.forward.z);
    m.m[3][0] = center.x;
    m.m[3][1] = center.y;
    m.m[3][2] = center.z;
    return m;
}

// Footprint-aware world matrix: aligns local [-sx/2, +sx/2] x [-sy/2, +sy/2] x [-sz/2, +sz/2]
// to the exact geometric center of the block's rotated occupied bounds.
inline MATRIX GetVoxelWorldMatrix(
    const VoxelCoord& coord,
    BlockFootprint footprint,
    float voxelSize,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn) {

    if (footprint.IsUnit()) {
        return GetVoxelWorldMatrix(coord, voxelSize, facing, quarterTurn);
    }

    const BlockOrientationBasis basis = OrientationToBasis(facing, quarterTurn);
    const VoxelCoord right = basis.Right();
    const VoxelBounds occupied = GetOccupiedBounds(coord, footprint, facing, quarterTurn);
    const VECTOR center = BoundsToWorldCenter(occupied, voxelSize);

    MATRIX m = MGetIdent();
    m.m[0][0] = static_cast<float>(right.x);
    m.m[0][1] = static_cast<float>(right.y);
    m.m[0][2] = static_cast<float>(right.z);
    m.m[1][0] = static_cast<float>(basis.up.x);
    m.m[1][1] = static_cast<float>(basis.up.y);
    m.m[1][2] = static_cast<float>(basis.up.z);
    m.m[2][0] = static_cast<float>(basis.forward.x);
    m.m[2][1] = static_cast<float>(basis.forward.y);
    m.m[2][2] = static_cast<float>(basis.forward.z);
    m.m[3][0] = center.x;
    m.m[3][1] = center.y;
    m.m[3][2] = center.z;
    return m;
}

inline MATRIX GetVoxelWorldMatrix(const VoxelBlock& block, float voxelSize) {
    return GetVoxelWorldMatrix(block.coord, block.footprint, voxelSize, block.facing, block.quarterTurn);
}

} // namespace Core3D
