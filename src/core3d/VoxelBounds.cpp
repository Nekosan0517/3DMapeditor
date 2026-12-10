#include "core3d/VoxelBounds.h"

#include <algorithm>

namespace Core3D {

VoxelBounds VoxelBounds::FromCorners(const VoxelCoord& a, const VoxelCoord& b) {
    VoxelBounds bounds;
    bounds.min = {
        (std::min)(a.x, b.x),
        (std::min)(a.y, b.y),
        (std::min)(a.z, b.z)
    };
    bounds.max = {
        (std::max)(a.x, b.x),
        (std::max)(a.y, b.y),
        (std::max)(a.z, b.z)
    };
    return bounds;
}

std::optional<VoxelBounds> VoxelBounds::FromCoords(const std::vector<VoxelCoord>& coords) {
    if (coords.empty()) {
        return std::nullopt;
    }
    VoxelBounds bounds{ coords.front(), coords.front() };
    for (size_t i = 1; i < coords.size(); ++i) {
        bounds.Expand(coords[i]);
    }
    return bounds;
}

std::optional<VoxelBounds> VoxelBounds::FromBlocks(const std::vector<VoxelBlock>& blocks) {
    if (blocks.empty()) {
        return std::nullopt;
    }
    VoxelBounds bounds{ blocks.front().coord, blocks.front().coord };
    for (size_t i = 1; i < blocks.size(); ++i) {
        bounds.Expand(blocks[i].coord);
    }
    return bounds;
}

void VoxelBounds::Expand(const VoxelCoord& coord) {
    min.x = (std::min)(min.x, coord.x);
    min.y = (std::min)(min.y, coord.y);
    min.z = (std::min)(min.z, coord.z);
    max.x = (std::max)(max.x, coord.x);
    max.y = (std::max)(max.y, coord.y);
    max.z = (std::max)(max.z, coord.z);
}

bool VoxelBounds::Contains(const VoxelCoord& c) const {
    return c.x >= min.x && c.x <= max.x &&
           c.y >= min.y && c.y <= max.y &&
           c.z >= min.z && c.z <= max.z;
}

VoxelCoord VoxelBounds::GetSize() const {
    return {
        max.x - min.x + 1,
        max.y - min.y + 1,
        max.z - min.z + 1
    };
}

size_t VoxelBounds::GetVolume() const {
    const VoxelCoord sz = GetSize();
    if (sz.x <= 0 || sz.y <= 0 || sz.z <= 0) {
        return 0;
    }
    return static_cast<size_t>(sz.x) * static_cast<size_t>(sz.y) * static_cast<size_t>(sz.z);
}

VoxelBounds VoxelBounds::Translated(const VoxelCoord& delta) const {
    return VoxelBounds{ min + delta, max + delta };
}

} // namespace Core3D
