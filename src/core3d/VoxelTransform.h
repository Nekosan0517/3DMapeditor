#pragma once

#include "core3d/Math3D.h"
#include "core3d/VoxelBounds.h"
#include "core3d/VoxelFootprint.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTypes.h"

namespace Core3D {

inline Vec3 VoxelToWorldCenter(const VoxelCoord& coord, float voxelSize) noexcept {
    return Vec3(
        static_cast<float>(coord.x) * voxelSize,
        static_cast<float>(coord.y) * voxelSize,
        static_cast<float>(coord.z) * voxelSize);
}

// Computes world-space AABB around a voxel center (writes only to outMin/outMax).
inline void MakeVoxelWorldAABB(
    const VoxelCoord& coord,
    float voxelSize,
    float halfExtent,
    Vec3& outMin,
    Vec3& outMax) noexcept {
    const Vec3 center = VoxelToWorldCenter(coord, voxelSize);
    const Vec3 half(halfExtent);
    outMin = center - half;
    outMax = center + half;
}

inline Vec3 BoundsToWorldCenter(const VoxelBounds& bounds, float voxelSize) noexcept {
    return Vec3(
        static_cast<float>(bounds.min.x + bounds.max.x) * 0.5f * voxelSize,
        static_cast<float>(bounds.min.y + bounds.max.y) * 0.5f * voxelSize,
        static_cast<float>(bounds.min.z + bounds.max.z) * 0.5f * voxelSize);
}

// Computes world-space AABB covering inclusive integer bounds padded by padHalfExtent on each side.
inline void BoundsToWorldAABB(
    const VoxelBounds& bounds,
    float voxelSize,
    float padHalfExtent,
    Vec3& outMin,
    Vec3& outMax) noexcept {
    outMin = Vec3(
        static_cast<float>(bounds.min.x) * voxelSize - padHalfExtent,
        static_cast<float>(bounds.min.y) * voxelSize - padHalfExtent,
        static_cast<float>(bounds.min.z) * voxelSize - padHalfExtent);
    outMax = Vec3(
        static_cast<float>(bounds.max.x) * voxelSize + padHalfExtent,
        static_cast<float>(bounds.max.y) * voxelSize + padHalfExtent,
        static_cast<float>(bounds.max.z) * voxelSize + padHalfExtent);
}

// Builds an exact left-handed column-vector world matrix from the integer orientation basis.
// Col0 = local +X (right = up x forward), Col1 = local +Y (up), Col2 = local +Z (forward), Col3 = center.
inline Mat4 GetVoxelWorldMatrix(
    const VoxelCoord& coord,
    float voxelSize,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn) noexcept {

    const BlockOrientationBasis basis = OrientationToBasis(facing, quarterTurn);
    const VoxelCoord right = basis.Right();
    const Vec3 center = VoxelToWorldCenter(coord, voxelSize);

    return BuildBasisMatrix(
        Vec3(static_cast<float>(right.x), static_cast<float>(right.y), static_cast<float>(right.z)),
        Vec3(static_cast<float>(basis.up.x), static_cast<float>(basis.up.y), static_cast<float>(basis.up.z)),
        Vec3(static_cast<float>(basis.forward.x), static_cast<float>(basis.forward.y), static_cast<float>(basis.forward.z)),
        center);
}

// Footprint-aware world matrix: aligns local [-sx/2, +sx/2] x [-sy/2, +sy/2] x [-sz/2, +sz/2]
// to the exact geometric center of the block's rotated occupied bounds.
inline Mat4 GetVoxelWorldMatrix(
    const VoxelCoord& coord,
    BlockFootprint footprint,
    float voxelSize,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn) noexcept {

    if (footprint.IsUnit()) {
        return GetVoxelWorldMatrix(coord, voxelSize, facing, quarterTurn);
    }

    const BlockOrientationBasis basis = OrientationToBasis(facing, quarterTurn);
    const VoxelCoord right = basis.Right();
    const VoxelBounds occupied = GetOccupiedBounds(coord, footprint, facing, quarterTurn);
    const Vec3 center = BoundsToWorldCenter(occupied, voxelSize);

    return BuildBasisMatrix(
        Vec3(static_cast<float>(right.x), static_cast<float>(right.y), static_cast<float>(right.z)),
        Vec3(static_cast<float>(basis.up.x), static_cast<float>(basis.up.y), static_cast<float>(basis.up.z)),
        Vec3(static_cast<float>(basis.forward.x), static_cast<float>(basis.forward.y), static_cast<float>(basis.forward.z)),
        center);
}

inline Mat4 GetVoxelWorldMatrix(const VoxelBlock& block, float voxelSize) noexcept {
    return GetVoxelWorldMatrix(block.coord, block.footprint, voxelSize, block.facing, block.quarterTurn);
}

} // namespace Core3D
