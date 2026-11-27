#pragma once

#include "map/Map.h"
#include "core3d/VoxelMap.h"
#include <array>
#include <string>
#include <vector>

namespace Core3D {

// Basic 3D scene object representation (optional free-placement format).
struct SceneObject3D {
    std::string id;
    std::string name;
    std::string modelPath;
    std::array<float, 3> position{ 0.0f, 0.0f, 0.0f };
    std::array<float, 3> rotationDeg{ 0.0f, 0.0f, 0.0f };
    std::array<float, 3> scale{ 1.0f, 1.0f, 1.0f };
    int layer = 0;
};

// JSON map serializer powered by nlohmann/json (2D legacy, 3D voxel grid, and 3D scene).
class MapJsonSerializer {
public:
    static bool SaveLegacyBlocks(const std::string& filePath, const std::vector<BlockData>& blocks);
    static bool LoadLegacyBlocks(const std::string& filePath, std::vector<BlockData>& outBlocks);

    // 3D voxel grid map with facing and 90-degree step rotation support.
    static bool SaveVoxelMap(const std::string& filePath, const VoxelMap& voxelMap);
    static bool LoadVoxelMap(const std::string& filePath, VoxelMap& outVoxelMap);

    static bool SaveScene3D(const std::string& filePath, const std::vector<SceneObject3D>& objects);
    static bool LoadScene3D(const std::string& filePath, std::vector<SceneObject3D>& outObjects);
};

} // namespace Core3D
