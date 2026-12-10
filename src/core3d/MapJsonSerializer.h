#pragma once

#include "core3d/VoxelMap.h"
#include <string>

namespace Core3D {

// JSON map serializer powered by nlohmann/json (3D voxel grid).
class MapJsonSerializer {
public:
    // 3D voxel grid map with facing and 90-degree step rotation support.
    static bool SaveVoxelMap(const std::string& filePath, const VoxelMap& voxelMap);
    static bool LoadVoxelMap(const std::string& filePath, VoxelMap& outVoxelMap);
};

} // namespace Core3D
