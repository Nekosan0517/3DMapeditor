#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Core3D {

// Shared 3-integer hash combiner for voxel and chunk coordinate keys.
inline size_t HashInt3(int a, int b, int c) noexcept {
    const size_t h1 = std::hash<int>{}(a);
    const size_t h2 = std::hash<int>{}(b);
    const size_t h3 = std::hash<int>{}(c);
    return h1 ^ (h2 * 0x9e3779b97f4a7c15ULL + 0x9e3779b9 + (h1 << 6) + (h1 >> 2))
              ^ (h3 * 0x517cc1b727220a95ULL);
}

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
        return HashInt3(c.x, c.y, c.z);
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
        return HashInt3(c.cx, c.cy, c.cz);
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

    bool operator==(const ColorRGB&) const = default;
};

struct BlockLightSpec {
    static constexpr float kMinIntensity = 0.1f;
    static constexpr float kMaxIntensity = 4.0f;
    static constexpr float kMinRange = 1.0f;
    static constexpr float kMaxRange = 24.0f;

    bool enabled = false;
    ColorRGB color{ 255, 235, 190 };
    float intensity = 1.2f;
    float range = 6.0f; // voxel units

    bool operator==(const BlockLightSpec&) const = default;
};

constexpr BlockLightSpec SanitizeBlockLightSpec(BlockLightSpec spec) noexcept {
    if (spec.intensity < BlockLightSpec::kMinIntensity) spec.intensity = BlockLightSpec::kMinIntensity;
    if (spec.intensity > BlockLightSpec::kMaxIntensity) spec.intensity = BlockLightSpec::kMaxIntensity;
    if (spec.range < BlockLightSpec::kMinRange) spec.range = BlockLightSpec::kMinRange;
    if (spec.range > BlockLightSpec::kMaxRange) spec.range = BlockLightSpec::kMaxRange;
    return spec;
}

struct BlockFootprint {
    uint16_t x = 1;
    uint16_t y = 1;
    uint16_t z = 1;

    constexpr bool IsUnit() const noexcept {
        return x <= 1 && y <= 1 && z <= 1;
    }

    constexpr BlockFootprint Sanitized() const noexcept {
        return {
            x >= 1 ? x : static_cast<uint16_t>(1),
            y >= 1 ? y : static_cast<uint16_t>(1),
            z >= 1 ? z : static_cast<uint16_t>(1)
        };
    }

    constexpr uint64_t Volume() const noexcept {
        const BlockFootprint s = Sanitized();
        return static_cast<uint64_t>(s.x) * static_cast<uint64_t>(s.y) * static_cast<uint64_t>(s.z);
    }

    bool operator==(const BlockFootprint&) const = default;
};

struct VoxelBlock {
    VoxelCoord coord{};
    std::string blockId;
    std::string modelPath;
    BlockFacing facing = BlockFacing::North;
    BlockQuarterTurn quarterTurn = BlockQuarterTurn::Deg0;
    BlockFootprint footprint{};
    bool hasOrientation = false;
    bool useCustomColor = false;
    bool isEmissive = false;
    ColorRGB customColor{ 200, 200, 200 };
    // Sorted key-value pairs so empty metadata allocates zero heap memory.
    std::vector<std::pair<std::string, std::string>> metadata;

    bool operator==(const VoxelBlock&) const = default;
};

// Normalizes quarter-turn step count into [0, 3].
constexpr int NormalizeQuarterSteps(int quarterSteps) noexcept {
    return ((quarterSteps % 4) + 4) % 4;
}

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
    const int steps = (degrees >= 0) ? (degrees / 90) : -((-degrees + 89) / 90);
    return static_cast<BlockQuarterTurn>(NormalizeQuarterSteps(steps));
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

inline std::string FormatFootprint(BlockFootprint footprint) {
    const BlockFootprint s = footprint.Sanitized();
    return std::to_string(s.x) + "x" +
           std::to_string(s.y) + "x" +
           std::to_string(s.z);
}

inline std::vector<VoxelCoord> ExtractCoords(const std::vector<VoxelBlock>& blocks) {
    std::vector<VoxelCoord> coords;
    coords.reserve(blocks.size());
    for (const auto& block : blocks) {
        coords.push_back(block.coord);
    }
    return coords;
}

} // namespace Core3D
