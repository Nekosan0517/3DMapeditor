#pragma once

#include "core3d/VoxelBounds.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTypes.h"

namespace Core3D {

// Computes world-axis occupied dimensions (wx, wy, wz) after applying (facing, turn) to a local footprint.
VoxelCoord GetRotatedFootprintSize(
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn) noexcept;

// Computes inclusive integer bounds [anchor, anchor + rotatedSize - (1,1,1)] with int32 overflow check.
// Returns false if the footprint would overflow int32 coordinates.
bool TryComputeOccupiedBounds(
    const VoxelCoord& anchor,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn,
    VoxelBounds& outBounds) noexcept;

// Computes inclusive integer occupied bounds for an anchor and footprint (clamps on extreme overflow).
VoxelBounds GetOccupiedBounds(
    const VoxelCoord& anchor,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn) noexcept;

// Computes inclusive integer occupied bounds for a placed block using its coord, footprint, and orientation.
VoxelBounds GetBlockOccupiedBounds(const VoxelBlock& block) noexcept;

// Computes the placement anchor so a multi-block sits flush against a hit face without penetrating it.
// hitAdjacentCell is hitCoord + hitNormal; hitNormal is an axis-aligned unit normal (or zero for grid plane).
VoxelCoord ComputeAdjacentPlacementAnchor(
    const VoxelCoord& hitAdjacentCell,
    const VoxelCoord& hitNormal,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn) noexcept;

// Rotates a block's occupied bounds around the exact geometric center of pivotBounds using 2x continuous
// voxel intervals [2*min - 1, 2*max + 1], preserving exact adjacency across arbitrary mixed footprints.
VoxelCoord ComputeRotatedBlockAnchor(
    const VoxelBounds& blockBounds,
    const VoxelBounds& pivotBounds,
    RotateAxis axis,
    int quarterSteps,
    VoxelBounds* outRotatedBounds = nullptr) noexcept;

} // namespace Core3D

