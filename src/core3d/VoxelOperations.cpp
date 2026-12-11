#include "core3d/VoxelOperations.h"

#include "core3d/VoxelFootprint.h"
#include "core3d/VoxelOrientation.h"
#include <algorithm>

namespace Core3D {

const char* FillShapeToDisplayName(VoxelFillShape shape) {
    switch (shape) {
        case VoxelFillShape::SolidBox:        return "直方体（中詰め）";
        case VoxelFillShape::HollowBox:       return "中空ボックス（部屋）";
        case VoxelFillShape::WallsOnly:       return "壁のみ（4面）";
        case VoxelFillShape::FloorAndCeiling: return "床と天井";
        case VoxelFillShape::PlaneXZ:         return "水平面 XZ（床・屋根）";
        case VoxelFillShape::PlaneXY:         return "垂直面 XY（X軸壁）";
        case VoxelFillShape::PlaneZY:         return "垂直面 ZY（Z軸壁）";
    }
    return "直方体（中詰め）";
}

std::vector<VoxelCoord> GenerateFillCoords(
    const VoxelBounds& bounds,
    VoxelFillShape shape,
    bool* outTruncated) {

    if (outTruncated) {
        *outTruncated = false;
    }

    std::vector<VoxelCoord> coords;
    const int minX = bounds.min.x, maxX = bounds.max.x;
    const int minY = bounds.min.y, maxY = bounds.max.y;
    const int minZ = bounds.min.z, maxZ = bounds.max.z;
    if (minX > maxX || minY > maxY || minZ > maxZ) {
        return coords;
    }

    const size_t sx = static_cast<size_t>(maxX - minX) + 1;
    const size_t sy = static_cast<size_t>(maxY - minY) + 1;
    const size_t sz = static_cast<size_t>(maxZ - minZ) + 1;
    size_t estimated = bounds.GetVolume();
    switch (shape) {
        case VoxelFillShape::PlaneXZ: estimated = sx * sz; break;
        case VoxelFillShape::PlaneXY: estimated = sx * sy; break;
        case VoxelFillShape::PlaneZY: estimated = sy * sz; break;
        case VoxelFillShape::FloorAndCeiling: estimated = (minY == maxY ? 1 : 2) * sx * sz; break;
        case VoxelFillShape::WallsOnly:
            estimated = (sx <= 2 || sz <= 2) ? (sx * sy * sz) : (sy * (2 * sx + 2 * (sz - 2)));
            break;
        case VoxelFillShape::HollowBox:
            estimated = (sx <= 2 || sy <= 2 || sz <= 2)
                ? (sx * sy * sz)
                : (sx * sy * sz - (sx - 2) * (sy - 2) * (sz - 2));
            break;
        case VoxelFillShape::SolidBox:
        default: break;
    }
    coords.reserve((std::min)(estimated, MAX_BULK_FILL_BLOCKS));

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

    auto pushPlaneXZ = [&](int y) -> bool {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!pushCoord(x, y, z)) return false;
            }
        }
        return true;
    };

    auto pushPerimeterRing = [&](int y) -> bool {
        for (int x = minX; x <= maxX; ++x) {
            if (!pushCoord(x, y, minZ)) return false;
        }
        if (maxZ > minZ) {
            for (int x = minX; x <= maxX; ++x) {
                if (!pushCoord(x, y, maxZ)) return false;
            }
        }
        for (int z = minZ + 1; z < maxZ; ++z) {
            if (!pushCoord(minX, y, z)) return false;
            if (maxX > minX && !pushCoord(maxX, y, z)) return false;
        }
        return true;
    };

    switch (shape) {
        case VoxelFillShape::PlaneXZ:
            pushPlaneXZ(minY);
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
            if (!pushPlaneXZ(minY)) return coords;
            if (maxY > minY && !pushPlaneXZ(maxY)) return coords;
            break;

        case VoxelFillShape::WallsOnly:
            for (int y = minY; y <= maxY; ++y) {
                if (!pushPerimeterRing(y)) return coords;
            }
            break;

        case VoxelFillShape::HollowBox:
            if (!pushPlaneXZ(minY)) return coords;
            if (maxY > minY && !pushPlaneXZ(maxY)) return coords;
            for (int y = minY + 1; y < maxY; ++y) {
                if (!pushPerimeterRing(y)) return coords;
            }
            break;

        case VoxelFillShape::SolidBox:
        default:
            for (int y = minY; y <= maxY; ++y) {
                if (!pushPlaneXZ(y)) return coords;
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

    const BlockFootprint fp = templateBlock.footprint.Sanitized();
    if (fp.IsUnit()) {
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

    const VoxelCoord step = GetRotatedFootprintSize(fp, templateBlock.facing, templateBlock.quarterTurn);
    const VoxelCoord span = bounds.GetSize();
    const int nx = (step.x > 0) ? (span.x / step.x) : 0;
    const int ny = (step.y > 0) ? (span.y / step.y) : 0;
    const int nz = (step.z > 0) ? (span.z / step.z) : 0;
    if (nx <= 0 || ny <= 0 || nz <= 0) {
        if (outTruncated) *outTruncated = false;
        return {};
    }

    const VoxelBounds tiledBounds{ { 0, 0, 0 }, { nx - 1, ny - 1, nz - 1 } };
    auto tileCoords = GenerateFillCoords(tiledBounds, shape, outTruncated);
    std::vector<VoxelBlock> blocks;
    blocks.reserve(tileCoords.size());
    for (const auto& tc : tileCoords) {
        VoxelBlock b = templateBlock;
        b.footprint = fp;
        b.coord = {
            bounds.min.x + tc.x * step.x,
            bounds.min.y + tc.y * step.y,
            bounds.min.z + tc.z * step.z
        };
        blocks.push_back(std::move(b));
    }
    return blocks;
}

void VoxelClipboard::Clear() {
    m_blocks.clear();
    m_dimensions = { 0, 0, 0 };
    ++m_version;
}

void VoxelClipboard::CopyFrom(const std::vector<VoxelBlock>& blocks) {
    m_blocks = blocks;
    if (m_blocks.empty()) {
        m_dimensions = { 0, 0, 0 };
    }
    else {
        NormalizeOriginAndDimensions();
    }
    ++m_version;
}

void VoxelClipboard::RotateY(bool clockwise) {
    if (m_blocks.empty()) {
        return;
    }

    const int quarterSteps = clockwise ? 1 : -1;
    const auto pivotBounds = VoxelBounds::FromBlocks(m_blocks);
    if (!pivotBounds) {
        return;
    }

    m_blocks = RotateBlocksAroundBoundsCenter(m_blocks, *pivotBounds, RotateAxis::Y, quarterSteps, false);
    NormalizeOriginAndDimensions();
    ++m_version;
}

std::vector<VoxelBlock> VoxelClipboard::InstantiateAt(const VoxelCoord& anchorCoord) const {
    std::vector<VoxelBlock> result;
    result.reserve(m_blocks.size());

    for (const auto& rel : m_blocks) {
        VoxelBlock placed = rel;
        placed.coord += anchorCoord;
        result.push_back(std::move(placed));
    }
    return result;
}

void VoxelClipboard::NormalizeOriginAndDimensions() {
    const auto bounds = VoxelBounds::FromBlocks(m_blocks);
    if (!bounds) {
        m_dimensions = { 0, 0, 0 };
        return;
    }

    if (!bounds->min.IsZero()) {
        for (auto& b : m_blocks) {
            b.coord -= bounds->min;
        }
    }
    m_dimensions = bounds->GetSize();
}

} // namespace Core3D
