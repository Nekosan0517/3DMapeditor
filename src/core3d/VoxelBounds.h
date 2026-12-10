#pragma once

#include "core3d/VoxelTypes.h"
#include <cstddef>
#include <optional>
#include <vector>

namespace Core3D {

// Normalized inclusive 3D integer bounding box [min, max].
struct VoxelBounds {
    VoxelCoord min{};
    VoxelCoord max{};

    bool operator==(const VoxelBounds& other) const = default;

    static VoxelBounds FromCorners(const VoxelCoord& a, const VoxelCoord& b);
    static std::optional<VoxelBounds> FromCoords(const std::vector<VoxelCoord>& coords);
    static std::optional<VoxelBounds> FromBlocks(const std::vector<VoxelBlock>& blocks);

    void Expand(const VoxelCoord& coord);
    bool Contains(const VoxelCoord& c) const;
    VoxelCoord GetSize() const;
    size_t GetVolume() const;
    VoxelBounds Translated(const VoxelCoord& delta) const;
};

} // namespace Core3D
