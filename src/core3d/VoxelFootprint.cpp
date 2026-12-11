#include "core3d/VoxelFootprint.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace Core3D {

namespace {

constexpr int AbsInt(int v) noexcept {
    return (v < 0) ? -v : v;
}

constexpr int FloorDiv2(int v) noexcept {
    return (v >= 0) ? (v / 2) : -(((-v) + 1) / 2);
}

constexpr int ClampToInt32(int64_t v) noexcept {
    constexpr int64_t kMin = (std::numeric_limits<int>::min)();
    constexpr int64_t kMax = (std::numeric_limits<int>::max)();
    if (v < kMin) return (std::numeric_limits<int>::min)();
    if (v > kMax) return (std::numeric_limits<int>::max)();
    return static_cast<int>(v);
}

} // namespace

VoxelCoord GetRotatedFootprintSize(
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn) noexcept {

    const BlockFootprint s = footprint.Sanitized();
    if (s.IsUnit()) {
        return { 1, 1, 1 };
    }

    const BlockOrientationBasis basis = OrientationToBasis(facing, turn);
    const VoxelCoord right = basis.Right();
    const int sx = static_cast<int>(s.x);
    const int sy = static_cast<int>(s.y);
    const int sz = static_cast<int>(s.z);

    return {
        AbsInt(right.x) * sx + AbsInt(basis.up.x) * sy + AbsInt(basis.forward.x) * sz,
        AbsInt(right.y) * sx + AbsInt(basis.up.y) * sy + AbsInt(basis.forward.y) * sz,
        AbsInt(right.z) * sx + AbsInt(basis.up.z) * sy + AbsInt(basis.forward.z) * sz
    };
}

bool TryComputeOccupiedBounds(
    const VoxelCoord& anchor,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn,
    VoxelBounds& outBounds) noexcept {

    const VoxelCoord sz = GetRotatedFootprintSize(footprint, facing, turn);
    const int64_t maxX = static_cast<int64_t>(anchor.x) + static_cast<int64_t>(sz.x) - 1;
    const int64_t maxY = static_cast<int64_t>(anchor.y) + static_cast<int64_t>(sz.y) - 1;
    const int64_t maxZ = static_cast<int64_t>(anchor.z) + static_cast<int64_t>(sz.z) - 1;

    constexpr int64_t kMin = (std::numeric_limits<int>::min)();
    constexpr int64_t kMax = (std::numeric_limits<int>::max)();
    if (maxX < kMin || maxX > kMax || maxY < kMin || maxY > kMax || maxZ < kMin || maxZ > kMax) {
        return false;
    }

    outBounds = VoxelBounds{
        anchor,
        { static_cast<int>(maxX), static_cast<int>(maxY), static_cast<int>(maxZ) }
    };
    return true;
}

VoxelBounds GetOccupiedBounds(
    const VoxelCoord& anchor,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn) noexcept {

    const VoxelCoord sz = GetRotatedFootprintSize(footprint, facing, turn);
    return VoxelBounds{
        anchor,
        {
            ClampToInt32(static_cast<int64_t>(anchor.x) + static_cast<int64_t>(sz.x) - 1),
            ClampToInt32(static_cast<int64_t>(anchor.y) + static_cast<int64_t>(sz.y) - 1),
            ClampToInt32(static_cast<int64_t>(anchor.z) + static_cast<int64_t>(sz.z) - 1)
        }
    };
}

VoxelBounds GetBlockOccupiedBounds(const VoxelBlock& block) noexcept {
    if (block.footprint.IsUnit()) {
        return VoxelBounds{ block.coord, block.coord };
    }
    return GetOccupiedBounds(block.coord, block.footprint, block.facing, block.quarterTurn);
}

VoxelCoord ComputeAdjacentPlacementAnchor(
    const VoxelCoord& hitAdjacentCell,
    const VoxelCoord& hitNormal,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn turn) noexcept {

    if (footprint.IsUnit()) {
        return hitAdjacentCell;
    }

    const VoxelCoord sz = GetRotatedFootprintSize(footprint, facing, turn);
    return {
        (hitNormal.x < 0) ? (hitAdjacentCell.x - (sz.x - 1)) : hitAdjacentCell.x,
        (hitNormal.y < 0) ? (hitAdjacentCell.y - (sz.y - 1)) : hitAdjacentCell.y,
        (hitNormal.z < 0) ? (hitAdjacentCell.z - (sz.z - 1)) : hitAdjacentCell.z
    };
}

VoxelCoord ComputeRotatedBlockAnchor(
    const VoxelBounds& blockBounds,
    const VoxelBounds& pivotBounds,
    RotateAxis axis,
    int quarterSteps,
    VoxelBounds* outRotatedBounds) noexcept {

    const int steps = NormalizeQuarterSteps(quarterSteps);
    if (steps == 0) {
        if (outRotatedBounds) {
            *outRotatedBounds = blockBounds;
        }
        return blockBounds.min;
    }

    // Pivot center in 2x coordinates: C2 = pivot.min + pivot.max.
    // Block continuous interval in 2x coordinates: [2*bMin - 1, 2*bMax + 1].
    const VoxelCoord sum{
        pivotBounds.min.x + pivotBounds.max.x,
        pivotBounds.min.y + pivotBounds.max.y,
        pivotBounds.min.z + pivotBounds.max.z
    };
    const VoxelCoord relLo{
        blockBounds.min.x * 2 - 1 - sum.x,
        blockBounds.min.y * 2 - 1 - sum.y,
        blockBounds.min.z * 2 - 1 - sum.z
    };
    const VoxelCoord relHi{
        blockBounds.max.x * 2 + 1 - sum.x,
        blockBounds.max.y * 2 + 1 - sum.y,
        blockBounds.max.z * 2 + 1 - sum.z
    };

    const VoxelCoord rotLo = RotateCoordAroundAxis(relLo, axis, steps);
    const VoxelCoord rotHi = RotateCoordAroundAxis(relHi, axis, steps);

    const VoxelCoord minRot{
        (std::min)(rotLo.x, rotHi.x),
        (std::min)(rotLo.y, rotHi.y),
        (std::min)(rotLo.z, rotHi.z)
    };
    const VoxelCoord maxRot{
        (std::max)(rotLo.x, rotHi.x),
        (std::max)(rotLo.y, rotHi.y),
        (std::max)(rotLo.z, rotHi.z)
    };

    // newLo2 = sum + minRot = 2 * newMin - 1  =>  newMin = FloorDiv2(sum + minRot + 1).
    const VoxelCoord newMin{
        FloorDiv2(sum.x + minRot.x + 1),
        FloorDiv2(sum.y + minRot.y + 1),
        FloorDiv2(sum.z + minRot.z + 1)
    };

    if (outRotatedBounds) {
        const VoxelCoord newSize{
            (maxRot.x - minRot.x) / 2,
            (maxRot.y - minRot.y) / 2,
            (maxRot.z - minRot.z) / 2
        };
        *outRotatedBounds = VoxelBounds{
            newMin,
            {
                newMin.x + newSize.x - 1,
                newMin.y + newSize.y - 1,
                newMin.z + newSize.z - 1
            }
        };
    }

    return newMin;
}

} // namespace Core3D

