#pragma once

#include "core3d/VoxelSelection.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <vector>

namespace Core3D {

// World coordinate axis for 90-degree 3D rotation gizmo and operations.
enum class RotateAxis : uint8_t {
    X = 0, // Red ring (YZ plane)
    Y = 1, // Green ring (XZ plane)
    Z = 2  // Blue ring (XY plane)
};

struct BlockOrientationBasis {
    VoxelCoord forward{ 0, 0, 1 }; // Local +Z mapped to world integer unit axis
    VoxelCoord up{ 0, 1, 0 };      // Local +Y mapped to world integer unit axis

    bool operator==(const BlockOrientationBasis& other) const {
        return forward == other.forward && up == other.up;
    }
};

const char* RotateAxisToDisplayName(RotateAxis axis);

// Normalizes quarter-turn step count into [0, 3].
int NormalizeQuarterSteps(int quarterSteps);

// Exact integer 90-degree rotation matching DxLib MGetRotX/Y/Z(+pi/2 * quarterSteps).
VoxelCoord RotateCoordAroundAxis(const VoxelCoord& v, RotateAxis axis, int quarterSteps);

// Bijective mapping between the 24 (BlockFacing, BlockQuarterTurn) poses and integer (forward, up) axes.
BlockOrientationBasis OrientationToBasis(BlockFacing facing, BlockQuarterTurn turn);
void BasisToOrientation(
    const BlockOrientationBasis& basis,
    BlockFacing& outFacing,
    BlockQuarterTurn& outTurn);

// Rotates a block's orientation around a world axis by 90 * quarterSteps degrees.
void RotateBlockAroundWorldAxis(
    BlockFacing& facing,
    BlockQuarterTurn& turn,
    RotateAxis axis,
    int quarterSteps);

// Computes an integer grid pivot at the center of bounds so rotated voxels always land on integer grid cells.
VoxelCoord ComputeSelectionRotationPivot(const VoxelBounds& bounds);

// Rotates a group of blocks (positions and orientations) around pivot by 90 * quarterSteps degrees.
std::vector<VoxelBlock> RotateBlocksAroundPivot(
    const std::vector<VoxelBlock>& blocks,
    const VoxelCoord& pivot,
    RotateAxis axis,
    int quarterSteps,
    bool enableOrientationForSingle = false);

} // namespace Core3D
