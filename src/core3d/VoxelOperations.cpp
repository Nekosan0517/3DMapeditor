#include "core3d/VoxelOperations.h"

#include <algorithm>

namespace Core3D {

const char* FillShapeToDisplayName(VoxelFillShape shape) {
    switch (shape) {
        case VoxelFillShape::SolidBox:        return "Solid Box (Cuboid)";
        case VoxelFillShape::HollowBox:       return "Hollow Box (Room Shell)";
        case VoxelFillShape::WallsOnly:       return "Walls Only (4 Sides)";
        case VoxelFillShape::FloorAndCeiling: return "Floor & Ceiling";
        case VoxelFillShape::PlaneXZ:         return "Plane XZ (Ground / Roof)";
        case VoxelFillShape::PlaneXY:         return "Plane XY (Wall along X)";
        case VoxelFillShape::PlaneZY:         return "Plane ZY (Wall along Z)";
    }
    return "Solid Box (Cuboid)";
}

std::vector<VoxelCoord> GenerateFillCoords(
    const VoxelBounds& bounds,
    VoxelFillShape shape,
    bool* outTruncated) {

    if (outTruncated) {
        *outTruncated = false;
    }

    std::vector<VoxelCoord> coords;
    const size_t estimated = (std::min)(bounds.GetVolume(), MAX_BULK_FILL_BLOCKS);
    coords.reserve(estimated);

    auto pushCoord = [&](int x, int y, int z) -> bool {
        if (coords.size() >= MAX_BULK_FILL_BLOCKS) {
            if (outTruncated) {
                *outTruncated = true;
            }
            return false;
        }
        coords.push_back(VoxelCoord{ x, y, z });
        return true;
    };

    const int minX = bounds.min.x;
    const int maxX = bounds.max.x;
    const int minY = bounds.min.y;
    const int maxY = bounds.max.y;
    const int minZ = bounds.min.z;
    const int maxZ = bounds.max.z;

    switch (shape) {
        case VoxelFillShape::PlaneXZ:
            for (int z = minZ; z <= maxZ; ++z) {
                for (int x = minX; x <= maxX; ++x) {
                    if (!pushCoord(x, minY, z)) return coords;
                }
            }
            break;

        case VoxelFillShape::PlaneXY:
            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    if (!pushCoord(x, y, minZ)) return coords;
                }
            }
            break;

        case VoxelFillShape::PlaneZY:
            for (int y = minY; y <= maxY; ++y) {
                for (int z = minZ; z <= maxZ; ++z) {
                    if (!pushCoord(minX, y, z)) return coords;
                }
            }
            break;

        case VoxelFillShape::FloorAndCeiling:
            for (int y = minY; y <= maxY; ++y) {
                if (y != minY && y != maxY) continue;
                for (int z = minZ; z <= maxZ; ++z) {
                    for (int x = minX; x <= maxX; ++x) {
                        if (!pushCoord(x, y, z)) return coords;
                    }
                }
            }
            break;

        case VoxelFillShape::WallsOnly:
            for (int y = minY; y <= maxY; ++y) {
                for (int z = minZ; z <= maxZ; ++z) {
                    for (int x = minX; x <= maxX; ++x) {
                        bool isWall = (x == minX || x == maxX || z == minZ || z == maxZ);
                        if (isWall) {
                            if (!pushCoord(x, y, z)) return coords;
                        }
                    }
                }
            }
            break;

        case VoxelFillShape::HollowBox:
            for (int y = minY; y <= maxY; ++y) {
                for (int z = minZ; z <= maxZ; ++z) {
                    for (int x = minX; x <= maxX; ++x) {
                        bool isShell = (x == minX || x == maxX ||
                                        y == minY || y == maxY ||
                                        z == minZ || z == maxZ);
                        if (isShell) {
                            if (!pushCoord(x, y, z)) return coords;
                        }
                    }
                }
            }
            break;

        case VoxelFillShape::SolidBox:
        default:
            for (int y = minY; y <= maxY; ++y) {
                for (int z = minZ; z <= maxZ; ++z) {
                    for (int x = minX; x <= maxX; ++x) {
                        if (!pushCoord(x, y, z)) return coords;
                    }
                }
            }
            break;
    }

    return coords;
}

std::vector<VoxelBlock> BuildFillBlocks(
    const VoxelBounds& bounds,
    VoxelFillShape shape,
    const VoxelBlock& templateBlock,
    bool* outTruncated) {

    auto coords = GenerateFillCoords(bounds, shape, outTruncated);
    std::vector<VoxelBlock> blocks;
    blocks.reserve(coords.size());

    for (const auto& coord : coords) {
        VoxelBlock b = templateBlock;
        b.coord = coord;
        blocks.push_back(std::move(b));
    }
    return blocks;
}

void VoxelClipboard::Clear() {
    m_blocks.clear();
    m_dimensions = { 0, 0, 0 };
}

void VoxelClipboard::CopyFrom(const std::vector<VoxelBlock>& blocks) {
    Clear();
    if (blocks.empty()) {
        return;
    }

    VoxelCoord minC = blocks.front().coord;
    for (const auto& b : blocks) {
        minC.x = (std::min)(minC.x, b.coord.x);
        minC.y = (std::min)(minC.y, b.coord.y);
        minC.z = (std::min)(minC.z, b.coord.z);
    }

    m_blocks.reserve(blocks.size());
    for (const auto& b : blocks) {
        VoxelBlock rel = b;
        rel.coord.x -= minC.x;
        rel.coord.y -= minC.y;
        rel.coord.z -= minC.z;
        m_blocks.push_back(std::move(rel));
    }
    RecomputeDimensions();
}

void VoxelClipboard::RotateY(bool clockwise) {
    if (m_blocks.empty()) {
        return;
    }

    // Rotate relative coordinates around Y axis:
    // +90 deg CW (North(+Z) -> East(+X)): (x, z) -> (z, -x)
    // -90 deg CCW (North(+Z) -> West(-X)): (x, z) -> (-z, x)
    VoxelCoord minC{ 0, 0, 0 };
    bool first = true;

    for (auto& b : m_blocks) {
        int oldX = b.coord.x;
        int oldZ = b.coord.z;
        if (clockwise) {
            b.coord.x = oldZ;
            b.coord.z = -oldX;
            if (b.hasOrientation) {
                RotateBlockClockwise(b.facing, b.quarterTurn);
            }
        }
        else {
            b.coord.x = -oldZ;
            b.coord.z = oldX;
            if (b.hasOrientation) {
                RotateBlockCounterClockwise(b.facing, b.quarterTurn);
            }
        }

        if (first) {
            minC = b.coord;
            first = false;
        }
        else {
            minC.x = (std::min)(minC.x, b.coord.x);
            minC.y = (std::min)(minC.y, b.coord.y);
            minC.z = (std::min)(minC.z, b.coord.z);
        }
    }

    // Re-normalize origin to (0, 0, 0)
    for (auto& b : m_blocks) {
        b.coord.x -= minC.x;
        b.coord.y -= minC.y;
        b.coord.z -= minC.z;
    }
    RecomputeDimensions();
}

std::vector<VoxelBlock> VoxelClipboard::InstantiateAt(const VoxelCoord& anchorCoord) const {
    std::vector<VoxelBlock> result;
    result.reserve(m_blocks.size());

    for (const auto& rel : m_blocks) {
        VoxelBlock placed = rel;
        placed.coord.x += anchorCoord.x;
        placed.coord.y += anchorCoord.y;
        placed.coord.z += anchorCoord.z;
        result.push_back(std::move(placed));
    }
    return result;
}

void VoxelClipboard::RecomputeDimensions() {
    if (m_blocks.empty()) {
        m_dimensions = { 0, 0, 0 };
        return;
    }
    VoxelCoord maxC = m_blocks.front().coord;
    for (const auto& b : m_blocks) {
        maxC.x = (std::max)(maxC.x, b.coord.x);
        maxC.y = (std::max)(maxC.y, b.coord.y);
        maxC.z = (std::max)(maxC.z, b.coord.z);
    }
    m_dimensions = { maxC.x + 1, maxC.y + 1, maxC.z + 1 };
}

} // namespace Core3D
