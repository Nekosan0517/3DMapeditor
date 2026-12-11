#pragma once

#include "core3d/VoxelTypes.h"
#include <filesystem>
#include <string>
#include <vector>

namespace Core3D {

struct VoxelBlockCell {
    VoxelCoord coord{};
    ColorRGB color{ 200, 200, 200 };
    bool emissive = false;
};

// User-authored sub-voxel model that compiles into a 1x1x1 or multi-block map asset.
struct VoxelBlockAsset {
    std::string name;
    int resolution = 16; // Sub-voxels per single map block (UI presets: 8, 16, 32)
    BlockFootprint footprint{};
    bool hasOrientation = true;
    BlockLightSpec light{};
    std::vector<VoxelBlockCell> voxels;
};

namespace VoxelBlockAssetIO {

constexpr const char* kExtension = ".vblock.json";
constexpr int kMinResolution = 4;
constexpr int kMaxResolution = 256;

bool IsVoxelBlockFile(const std::filesystem::path& path);
std::string StripVoxelBlockExtension(const std::string& filenameUtf8);

bool SaveToJson(
    const std::filesystem::path& filePath,
    const VoxelBlockAsset& asset,
    std::string* outError = nullptr);

bool LoadFromJson(
    const std::filesystem::path& filePath,
    VoxelBlockAsset& outAsset,
    std::string* outError = nullptr);

ColorRGB ComputeRepresentativeColor(const VoxelBlockAsset& asset);

} // namespace VoxelBlockAssetIO
} // namespace Core3D
