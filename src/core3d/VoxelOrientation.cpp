#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelOrientation.h"

#include <algorithm>
#include <array>

namespace Core3D {

namespace {

int FloorDiv2(int value) {
    return (value >= 0) ? (value / 2) : -((-value + 1) / 2);
}

VoxelCoord RotateCoordOnce(const VoxelCoord& v, RotateAxis axis) {
    // Matches DxLib left-handed row-vector matrices MGetRotX/Y/Z(+pi/2):
    // X +90: (x, y, z) -> (x, -z, y)
    // Y +90: (x, y, z) -> (z, y, -x)
    // Z +90: (x, y, z) -> (-y, x, z)
    switch (axis) {
        case RotateAxis::X: return { v.x, -v.z, v.y };
        case RotateAxis::Y: return { v.z, v.y, -v.x };
        case RotateAxis::Z: return { -v.y, v.x, v.z };
    }
    return v;
}

} // namespace

const char* RotateAxisToDisplayName(RotateAxis axis) {
    switch (axis) {
        case RotateAxis::X: return "X軸";
        case RotateAxis::Y: return "Y軸";
        case RotateAxis::Z: return "Z軸";
    }
    return "Y軸";
}

VoxelCoord RotateCoordAroundAxis(const VoxelCoord& v, RotateAxis axis, int quarterSteps) {
    const int steps = NormalizeQuarterSteps(quarterSteps);
    VoxelCoord cur = v;
    for (int i = 0; i < steps; ++i) {
        cur = RotateCoordOnce(cur, axis);
    }
    return cur;
}

namespace {

BlockOrientationBasis ComputeOrientationBasisRaw(BlockFacing facing, BlockQuarterTurn turn) {
    const int turnSteps = static_cast<int>(turn) & 3;
    if (facing == BlockFacing::Up) {
        BlockOrientationBasis basis{ { 0, 1, 0 }, { 0, 0, -1 } };
        basis.up = RotateCoordAroundAxis(basis.up, RotateAxis::Y, turnSteps);
        return basis;
    }
    if (facing == BlockFacing::Down) {
        BlockOrientationBasis basis{ { 0, -1, 0 }, { 0, 0, 1 } };
        basis.up = RotateCoordAroundAxis(basis.up, RotateAxis::Y, turnSteps);
        return basis;
    }
    int yawSteps = 0;
    switch (facing) {
        case BlockFacing::North: yawSteps = 0; break;
        case BlockFacing::East:  yawSteps = 1; break;
        case BlockFacing::South: yawSteps = 2; break;
        case BlockFacing::West:  yawSteps = 3; break;
        default:                 yawSteps = 0; break;
    }
    const VoxelCoord localUp = RotateCoordAroundAxis({ 0, 1, 0 }, RotateAxis::Z, turnSteps);
    return {
        RotateCoordAroundAxis({ 0, 0, 1 }, RotateAxis::Y, yawSteps),
        RotateCoordAroundAxis(localUp, RotateAxis::Y, yawSteps)
    };
}

struct OrientationTables {
    std::array<BlockOrientationBasis, 24> basis{};
    std::array<std::array<std::array<uint8_t, 4>, 3>, 24> rotateLut{};
};

const OrientationTables& GetOrientationTables() {
    static const OrientationTables kTables = []() {
        OrientationTables tbl{};
        for (uint8_t f = 0; f < 6; ++f) {
            for (uint8_t t = 0; t < 4; ++t) {
                tbl.basis[static_cast<size_t>(f * 4 + t)] =
                    ComputeOrientationBasisRaw(static_cast<BlockFacing>(f), static_cast<BlockQuarterTurn>(t));
            }
        }
        for (uint8_t ori = 0; ori < 24; ++ori) {
            for (int a = 0; a < 3; ++a) {
                const RotateAxis axis = static_cast<RotateAxis>(a);
                for (int s = 0; s < 4; ++s) {
                    BlockOrientationBasis b = tbl.basis[ori];
                    b.forward = RotateCoordAroundAxis(b.forward, axis, s);
                    b.up = RotateCoordAroundAxis(b.up, axis, s);
                    uint8_t matched = ori;
                    for (uint8_t cand = 0; cand < 24; ++cand) {
                        if (tbl.basis[cand] == b) { matched = cand; break; }
                    }
                    tbl.rotateLut[ori][static_cast<size_t>(a)][static_cast<size_t>(s)] = matched;
                }
            }
        }
        return tbl;
    }();
    return kTables;
}

} // namespace

BlockOrientationBasis OrientationToBasis(BlockFacing facing, BlockQuarterTurn turn) {
    const size_t f = static_cast<size_t>(facing) < 6 ? static_cast<size_t>(facing) : 0u;
    const size_t t = static_cast<size_t>(turn) & 3u;
    return GetOrientationTables().basis[f * 4u + t];
}

void BasisToOrientation(
    const BlockOrientationBasis& basis,
    BlockFacing& outFacing,
    BlockQuarterTurn& outTurn) {

    const auto& table = GetOrientationTables().basis;
    for (uint8_t i = 0; i < 24; ++i) {
        if (table[i] == basis) {
            outFacing = static_cast<BlockFacing>(i >> 2);
            outTurn = static_cast<BlockQuarterTurn>(i & 3u);
            return;
        }
    }
}

void RotateBlockAroundWorldAxis(
    BlockFacing& facing,
    BlockQuarterTurn& turn,
    RotateAxis axis,
    int quarterSteps) {

    const int steps = NormalizeQuarterSteps(quarterSteps);
    if (steps == 0) {
        return;
    }
    const size_t f = static_cast<size_t>(facing) < 6 ? static_cast<size_t>(facing) : 0u;
    const size_t t = static_cast<size_t>(turn) & 3u;
    const size_t a = static_cast<size_t>(axis) < 3 ? static_cast<size_t>(axis) : 0u;
    const uint8_t next = GetOrientationTables().rotateLut[f * 4u + t][a][static_cast<size_t>(steps)];
    facing = static_cast<BlockFacing>(next >> 2);
    turn = static_cast<BlockQuarterTurn>(next & 3u);
}

void RotateBlockClockwise(BlockFacing& facing, BlockQuarterTurn& turn) {
    RotateBlockAroundWorldAxis(facing, turn, RotateAxis::Y, 1);
}

void RotateBlockCounterClockwise(BlockFacing& facing, BlockQuarterTurn& turn) {
    RotateBlockAroundWorldAxis(facing, turn, RotateAxis::Y, -1);
}

void StepBlockOrientation(
    BlockFacing& facing, BlockQuarterTurn& turn,
    BlockOrientStep step, BlockFacing fallbackHorizontal) {
    const BlockFacing horiz = IsHorizontalFacing(fallbackHorizontal) ? fallbackHorizontal : BlockFacing::North;
    switch (step) {
        case BlockOrientStep::Left:  RotateBlockCounterClockwise(facing, turn); break;
        case BlockOrientStep::Right: RotateBlockClockwise(facing, turn); break;
        case BlockOrientStep::Up:
            if (facing != BlockFacing::Up) {
                facing = (facing == BlockFacing::Down) ? horiz : BlockFacing::Up;
                turn = BlockQuarterTurn::Deg0;
            }
            break;
        case BlockOrientStep::Down:
            if (facing != BlockFacing::Down) {
                facing = (facing == BlockFacing::Up) ? horiz : BlockFacing::Down;
                turn = BlockQuarterTurn::Deg0;
            }
            break;
    }
}

std::vector<VoxelBlock> RotateBlocksAroundBoundsCenter(
    const std::vector<VoxelBlock>& blocks,
    const VoxelBounds& bounds,
    RotateAxis axis,
    int quarterSteps,
    bool enableOrientationForSingle) {

    const int steps = NormalizeQuarterSteps(quarterSteps);
    if (steps == 0 && (!enableOrientationForSingle || blocks.size() != 1)) {
        return blocks;
    }
    const VoxelCoord sum{
        bounds.min.x + bounds.max.x,
        bounds.min.y + bounds.max.y,
        bounds.min.z + bounds.max.z
    };

    std::vector<VoxelBlock> result;
    result.reserve(blocks.size());

    for (const auto& block : blocks) {
        VoxelBlock rotated = block;
        const VoxelCoord rel2{
            block.coord.x * 2 - sum.x,
            block.coord.y * 2 - sum.y,
            block.coord.z * 2 - sum.z
        };
        const VoxelCoord rotRel2 = RotateCoordAroundAxis(rel2, axis, steps);
        rotated.coord = {
            FloorDiv2(sum.x + rotRel2.x),
            FloorDiv2(sum.y + rotRel2.y),
            FloorDiv2(sum.z + rotRel2.z)
        };
        const bool shouldRotateOrientation =
            rotated.hasOrientation || (enableOrientationForSingle && blocks.size() == 1);
        if (shouldRotateOrientation) {
            RotateBlockAroundWorldAxis(rotated.facing, rotated.quarterTurn, axis, steps);
            if (enableOrientationForSingle && blocks.size() == 1 && steps != 0) {
                rotated.hasOrientation = true;
            }
        }
        result.push_back(std::move(rotated));
    }
    return result;
}

namespace {

uint8_t DirectionToFaceIndex(const VoxelCoord& d) {
    if (d.z < 0) return 0; // -Z
    if (d.z > 0) return 1; // +Z
    if (d.x < 0) return 2; // -X
    if (d.x > 0) return 3; // +X
    if (d.y > 0) return 4; // +Y
    return 5;              // -Y
}

const std::array<uint8_t, 6>& GetLocalToWorldFaceMap(BlockFacing facing, BlockQuarterTurn turn) {
    static const std::array<std::array<uint8_t, 6>, 24> kTable = []() {
        std::array<std::array<uint8_t, 6>, 24> tbl{};
        for (uint8_t f = 0; f < 6; ++f) {
            for (uint8_t t = 0; t < 4; ++t) {
                const BlockOrientationBasis b = OrientationToBasis(
                    static_cast<BlockFacing>(f), static_cast<BlockQuarterTurn>(t));
                const VoxelCoord right = b.Right();
                tbl[static_cast<size_t>(f) * 4 + t] = {
                    DirectionToFaceIndex({ -b.forward.x, -b.forward.y, -b.forward.z }),
                    DirectionToFaceIndex(b.forward),
                    DirectionToFaceIndex({ -right.x, -right.y, -right.z }),
                    DirectionToFaceIndex(right),
                    DirectionToFaceIndex(b.up),
                    DirectionToFaceIndex({ -b.up.x, -b.up.y, -b.up.z })
                };
            }
        }
        return tbl;
    }();
    const size_t fIdx = (std::min)(static_cast<size_t>(facing), static_cast<size_t>(5));
    const size_t tIdx = static_cast<size_t>(turn) & 3u;
    return kTable[fIdx * 4 + tIdx];
}

} // namespace

uint8_t RotateFaceMaskToWorld(uint8_t localMask, BlockFacing facing, BlockQuarterTurn turn) {
    if (localMask == 0u || localMask == 0x3Fu) {
        return localMask;
    }
    const auto& faceMap = GetLocalToWorldFaceMap(facing, turn);
    uint8_t worldMask = 0u;
    for (uint8_t lf = 0; lf < 6; ++lf) {
        if ((localMask & (1u << lf)) != 0) {
            worldMask |= static_cast<uint8_t>(1u << faceMap[lf]);
        }
    }
    return worldMask;
}

uint8_t ProjectWorldFaceMaskToLocal(uint8_t worldMask, BlockFacing facing, BlockQuarterTurn turn) {
    if (worldMask == 0u || worldMask == 0x3Fu) {
        return worldMask;
    }
    const auto& faceMap = GetLocalToWorldFaceMap(facing, turn);
    uint8_t localMask = 0u;
    for (uint8_t lf = 0; lf < 6; ++lf) {
        if ((worldMask & (1u << faceMap[lf])) != 0) {
            localMask |= static_cast<uint8_t>(1u << lf);
        }
    }
    return localMask;
}

} // namespace Core3D
