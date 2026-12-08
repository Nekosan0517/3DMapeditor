#pragma once

#include "DxLib.h"
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Core3D {

// Integer 3D grid coordinate (Y-up: X/Z horizontal plane, Y vertical layer).
struct VoxelCoord {
    int x = 0;
    int y = 0;
    int z = 0;

    bool operator==(const VoxelCoord& other) const = default;
    bool operator<(const VoxelCoord& other) const {
        if (y != other.y) return y < other.y;
        if (z != other.z) return z < other.z;
        return x < other.x;
    }

    constexpr VoxelCoord operator+(const VoxelCoord& other) const {
        return { x + other.x, y + other.y, z + other.z };
    }
    constexpr VoxelCoord operator-(const VoxelCoord& other) const {
        return { x - other.x, y - other.y, z - other.z };
    }
    VoxelCoord& operator+=(const VoxelCoord& other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }
    VoxelCoord& operator-=(const VoxelCoord& other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }
    constexpr bool IsZero() const {
        return x == 0 && y == 0 && z == 0;
    }
};

struct VoxelCoordHash {
    size_t operator()(const VoxelCoord& c) const noexcept {
        size_t h1 = std::hash<int>{}(c.x);
        size_t h2 = std::hash<int>{}(c.y);
        size_t h3 = std::hash<int>{}(c.z);
        return h1 ^ (h2 * 0x9e3779b97f4a7c15ULL + 0x9e3779b9 + (h1 << 6) + (h1 >> 2))
                  ^ (h3 * 0x517cc1b727220a95ULL);
    }
};

// 3D chunk coordinate (16x16x16 voxels per chunk).
struct VoxelChunkCoord {
    int cx = 0;
    int cy = 0;
    int cz = 0;

    bool operator==(const VoxelChunkCoord& other) const = default;
    bool operator<(const VoxelChunkCoord& other) const {
        if (cy != other.cy) return cy < other.cy;
        if (cz != other.cz) return cz < other.cz;
        return cx < other.cx;
    }
};

struct VoxelChunkCoordHash {
    size_t operator()(const VoxelChunkCoord& c) const noexcept {
        size_t h1 = std::hash<int>{}(c.cx);
        size_t h2 = std::hash<int>{}(c.cy);
        size_t h3 = std::hash<int>{}(c.cz);
        return h1 ^ (h2 * 0x9e3779b97f4a7c15ULL + 0x9e3779b9 + (h1 << 6) + (h1 >> 2))
                  ^ (h3 * 0x517cc1b727220a95ULL);
    }
};

// Primary facing direction for functional blocks (stairs, doors, switches, spawners, etc.).
enum class BlockFacing : uint8_t {
    North = 0, // +Z
    East  = 1, // +X
    South = 2, // -Z
    West  = 3, // -X
    Up    = 4, // +Y
    Down  = 5  // -Y
};

// Directional step for interactive WASD block orientation.
enum class BlockOrientStep : uint8_t {
    Left  = 0, // A: counter-clockwise around Y
    Right = 1, // D: clockwise around Y
    Up    = 2, // W: tilt upward (Down -> Horizontal -> Up)
    Down  = 3  // S: tilt downward (Up -> Horizontal -> Down)
};

// 90-degree step rotation around the facing/local axis.
enum class BlockQuarterTurn : uint8_t {
    Deg0   = 0,
    Deg90  = 1,
    Deg180 = 2,
    Deg270 = 3
};

struct ColorRGB {
    uint8_t r = 200;
    uint8_t g = 200;
    uint8_t b = 200;

    bool operator==(const ColorRGB& other) const {
        return r == other.r && g == other.g && b == other.b;
    }
    bool operator!=(const ColorRGB& other) const {
        return !(*this == other);
    }
};

struct VoxelBlock {
    VoxelCoord coord{};
    std::string blockId;
    std::string modelPath;
    BlockFacing facing = BlockFacing::North;
    BlockQuarterTurn quarterTurn = BlockQuarterTurn::Deg0;
    bool hasOrientation = false;
    bool useCustomColor = false;
    ColorRGB customColor{ 200, 200, 200 };
    // Sorted key-value pairs so empty metadata allocates zero heap memory.
    std::vector<std::pair<std::string, std::string>> metadata;
};

inline const char* FacingToString(BlockFacing facing) {
    switch (facing) {
        case BlockFacing::North: return "north";
        case BlockFacing::East:  return "east";
        case BlockFacing::South: return "south";
        case BlockFacing::West:  return "west";
        case BlockFacing::Up:    return "up";
        case BlockFacing::Down:  return "down";
    }
    return "north";
}

inline const char* FacingToDisplayName(BlockFacing facing) {
    switch (facing) {
        case BlockFacing::North: return "北 (+Z)";
        case BlockFacing::East:  return "東 (+X)";
        case BlockFacing::South: return "南 (-Z)";
        case BlockFacing::West:  return "西 (-X)";
        case BlockFacing::Up:    return "上 (+Y)";
        case BlockFacing::Down:  return "下 (-Y)";
    }
    return "北 (+Z)";
}

inline BlockFacing StringToFacing(const std::string& str) {
    if (str == "east")  return BlockFacing::East;
    if (str == "south") return BlockFacing::South;
    if (str == "west")  return BlockFacing::West;
    if (str == "up")    return BlockFacing::Up;
    if (str == "down")  return BlockFacing::Down;
    return BlockFacing::North;
}

inline int QuarterTurnToDegrees(BlockQuarterTurn turn) {
    return static_cast<int>(turn) * 90;
}

inline BlockQuarterTurn DegreesToQuarterTurn(int degrees) {
    int normalized = ((degrees % 360) + 360) % 360;
    return static_cast<BlockQuarterTurn>((normalized / 90) % 4);
}

// Rotate horizontal facing 90 degrees clockwise (North -> East -> South -> West).
// For Up/Down facing, rotates quarterTurn instead.
inline void RotateBlockClockwise(BlockFacing& facing, BlockQuarterTurn& turn) {
    switch (facing) {
        case BlockFacing::North: facing = BlockFacing::East;  break;
        case BlockFacing::East:  facing = BlockFacing::South; break;
        case BlockFacing::South: facing = BlockFacing::West;  break;
        case BlockFacing::West:  facing = BlockFacing::North; break;
        case BlockFacing::Up:
        case BlockFacing::Down:
            turn = static_cast<BlockQuarterTurn>((static_cast<uint8_t>(turn) + 1) % 4);
            break;
    }
}

// Rotate horizontal facing 90 degrees counter-clockwise (North -> West -> South -> East).
inline void RotateBlockCounterClockwise(BlockFacing& facing, BlockQuarterTurn& turn) {
    switch (facing) {
        case BlockFacing::North: facing = BlockFacing::West;  break;
        case BlockFacing::West:  facing = BlockFacing::South; break;
        case BlockFacing::South: facing = BlockFacing::East;  break;
        case BlockFacing::East:  facing = BlockFacing::North; break;
        case BlockFacing::Up:
        case BlockFacing::Down:
            turn = static_cast<BlockQuarterTurn>((static_cast<uint8_t>(turn) + 3) % 4);
            break;
    }
}

inline bool IsHorizontalFacing(BlockFacing facing) {
    return facing != BlockFacing::Up && facing != BlockFacing::Down;
}

inline const char* OrientStepToString(BlockOrientStep step) {
    switch (step) {
        case BlockOrientStep::Left:  return "-90°";
        case BlockOrientStep::Right: return "+90°";
        case BlockOrientStep::Up:    return "上";
        case BlockOrientStep::Down:  return "下";
    }
    return "";
}

// Apply one WASD orientation step (A/D horizontal rotation, W/S vertical tilt).
inline void StepBlockOrientation(
    BlockFacing& facing,
    BlockQuarterTurn& turn,
    BlockOrientStep step,
    BlockFacing fallbackHorizontal = BlockFacing::North) {
    const BlockFacing horiz = IsHorizontalFacing(fallbackHorizontal)
        ? fallbackHorizontal
        : BlockFacing::North;
    switch (step) {
        case BlockOrientStep::Left:
            RotateBlockCounterClockwise(facing, turn);
            break;
        case BlockOrientStep::Right:
            RotateBlockClockwise(facing, turn);
            break;
        case BlockOrientStep::Up:
            if (facing == BlockFacing::Down) {
                facing = horiz;
                turn = BlockQuarterTurn::Deg0;
            }
            else if (facing != BlockFacing::Up) {
                facing = BlockFacing::Up;
                turn = BlockQuarterTurn::Deg0;
            }
            break;
        case BlockOrientStep::Down:
            if (facing == BlockFacing::Up) {
                facing = horiz;
                turn = BlockQuarterTurn::Deg0;
            }
            else if (facing != BlockFacing::Down) {
                facing = BlockFacing::Down;
                turn = BlockQuarterTurn::Deg0;
            }
            break;
    }
}

// Pure formatting & conversion utilities (no side effects).
inline std::string FormatCoord(const VoxelCoord& coord) {
    return "(" + std::to_string(coord.x) + ", " +
           std::to_string(coord.y) + ", " +
           std::to_string(coord.z) + ")";
}

inline std::string FormatDimensions(const VoxelCoord& dims) {
    return std::to_string(dims.x) + "x" +
           std::to_string(dims.y) + "x" +
           std::to_string(dims.z);
}

inline std::vector<VoxelCoord> ExtractCoords(const std::vector<VoxelBlock>& blocks) {
    std::vector<VoxelCoord> coords;
    coords.reserve(blocks.size());
    for (const auto& block : blocks) {
        coords.push_back(block.coord);
    }
    return coords;
}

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

// Build a DxLib world transform matrix for a voxel block at grid coord with facing and quarter turn.
inline MATRIX GetVoxelWorldMatrix(
    const VoxelCoord& coord,
    float voxelSize,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn) {

    constexpr float kHalfPi = 1.57079632679f;
    MATRIX rot = MGetIdent();

    switch (facing) {
        case BlockFacing::North: rot = MGetRotY(0.0f);           break;
        case BlockFacing::East:  rot = MGetRotY(kHalfPi);        break;
        case BlockFacing::South: rot = MGetRotY(kHalfPi * 2.0f); break;
        case BlockFacing::West:  rot = MGetRotY(kHalfPi * 3.0f); break;
        case BlockFacing::Up:    rot = MGetRotX(-kHalfPi);       break;
        case BlockFacing::Down:  rot = MGetRotX(kHalfPi);        break;
    }

    if (quarterTurn != BlockQuarterTurn::Deg0) {
        float roll = static_cast<float>(static_cast<uint8_t>(quarterTurn)) * kHalfPi;
        if (facing == BlockFacing::Up || facing == BlockFacing::Down) {
            // Rotate around world Y after tilting Up/Down so facing stays vertical.
            rot = MMult(rot, MGetRotY(roll));
        }
        else {
            // Roll around local forward (+Z) before yawing to the horizontal facing.
            rot = MMult(MGetRotZ(roll), rot);
        }
    }

    MATRIX trans = MGetTranslate(VoxelToWorldCenter(coord, voxelSize));
    return MMult(rot, trans);
}

} // namespace Core3D
