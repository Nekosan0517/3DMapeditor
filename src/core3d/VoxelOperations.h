#pragma once

#include "core3d/VoxelBounds.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <vector>

namespace Core3D {

// Bulk fill shapes for planes (ground/roof/wall) and 3D volumes (solid/hollow/walls).
enum class VoxelFillShape : uint8_t {
    SolidBox = 0,        // Full 3D cuboid fill
    HollowBox = 1,       // 6-face outer shell (floor + ceiling + 4 walls)
    WallsOnly = 2,       // 4 vertical perimeter walls (no floor/ceiling)
    FloorAndCeiling = 3, // Bottom and top horizontal planes only
    PlaneXZ = 4,         // Single horizontal plane (ground / roof at min.y)
    PlaneXY = 5,         // Single vertical wall plane along X-Y (at min.z)
    PlaneZY = 6          // Single vertical wall plane along Z-Y (at min.x)
};

constexpr int FILL_SHAPE_COUNT = 7;

const char* FillShapeToDisplayName(VoxelFillShape shape);

// Safety cap to prevent accidental freezing on huge ranges.
constexpr size_t MAX_BULK_FILL_BLOCKS = 50000;

// Generates coordinates for the given 3D bounds and fill shape.
// Sets *outTruncated to true if the result was capped at MAX_BULK_FILL_BLOCKS.
std::vector<VoxelCoord> GenerateFillCoords(
    const VoxelBounds& bounds,
    VoxelFillShape shape,
    bool* outTruncated = nullptr);

// Builds concrete VoxelBlocks for a bulk fill operation using templateBlock as the prototype.
std::vector<VoxelBlock> BuildFillBlocks(
    const VoxelBounds& bounds,
    VoxelFillShape shape,
    const VoxelBlock& templateBlock,
    bool* outTruncated = nullptr);

// Relative-coordinate 3D clipboard supporting copy, 90-degree Y-axis rotation, and paste instantiation.
class VoxelClipboard {
public:
    void Clear();
    bool IsEmpty() const { return m_blocks.empty(); }
    size_t GetBlockCount() const { return m_blocks.size(); }
    VoxelCoord GetDimensions() const { return m_dimensions; }
    uint64_t GetVersion() const { return m_version; }
    const std::vector<VoxelBlock>& GetBlocks() const { return m_blocks; }

    // Stores blocks normalized relative to their minimum (x, y, z) corner.
    void CopyFrom(const std::vector<VoxelBlock>& blocks);

    // Rotates clipboard layout and block orientations around the Y axis by +/-90 degrees.
    void RotateY(bool clockwise);

    // Instantiates clipboard blocks positioned at anchorCoord.
    std::vector<VoxelBlock> InstantiateAt(const VoxelCoord& anchorCoord) const;

private:
    // Side effect: translates m_blocks so minimum corner is (0,0,0) and recomputes m_dimensions.
    void NormalizeOriginAndDimensions();

    std::vector<VoxelBlock> m_blocks;
    VoxelCoord m_dimensions{ 0, 0, 0 };
    uint64_t m_version = 0;
};

} // namespace Core3D
