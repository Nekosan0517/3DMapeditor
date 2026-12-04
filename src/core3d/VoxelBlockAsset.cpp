#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelBlockAsset.h"

#include "core3d/PathUtils.h"
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <nlohmann/json.hpp>

namespace Core3D {
namespace VoxelBlockAssetIO {

namespace {
using json = nlohmann::json;
} // namespace

bool IsVoxelBlockFile(const std::filesystem::path& path) {
    return PathUtils::EndsWithCaseInsensitive(PathUtils::PathToUtf8(path.filename()), kExtension);
}

std::string StripVoxelBlockExtension(const std::string& filenameUtf8) {
    const std::string ext(kExtension);
    if (PathUtils::EndsWithCaseInsensitive(filenameUtf8, ext)) {
        return filenameUtf8.substr(0, filenameUtf8.size() - ext.size());
    }
    return filenameUtf8;
}

bool SaveToJson(
    const std::filesystem::path& filePath,
    const VoxelBlockAsset& asset,
    std::string* outError) {

    std::error_code ec;
    const auto parent = filePath.parent_path();
    if (!parent.empty() && !std::filesystem::exists(parent, ec)) {
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            if (outError) {
                *outError = "フォルダの作成に失敗しました";
            }
            return false;
        }
    }

    json root;
    root["format"] = "3d-voxel-block";
    root["version"] = 1;
    root["name"] = asset.name;
    root["resolution"] = std::clamp(asset.resolution, kMinResolution, kMaxResolution);
    root["hasOrientation"] = asset.hasOrientation;

    json voxelArray = json::array();
    for (const auto& cell : asset.voxels) {
        voxelArray.push_back({
            { "x", cell.coord.x },
            { "y", cell.coord.y },
            { "z", cell.coord.z },
            { "r", cell.color.r },
            { "g", cell.color.g },
            { "b", cell.color.b }
        });
    }
    root["voxels"] = std::move(voxelArray);

    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        if (outError) {
            *outError = "ブロックファイルを開けませんでした";
        }
        return false;
    }

    ofs << root.dump(2);
    if (!ofs.good()) {
        if (outError) {
            *outError = "ブロックファイルの書き込みに失敗しました";
        }
        return false;
    }
    return true;
}

bool LoadFromJson(
    const std::filesystem::path& filePath,
    VoxelBlockAsset& outAsset,
    std::string* outError) {

    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open()) {
        if (outError) {
            *outError = "ブロックファイルを開けませんでした";
        }
        return false;
    }

    try {
        json root = json::parse(ifs);
        if (!root.is_object() || !root.contains("voxels") || !root["voxels"].is_array()) {
            if (outError) {
                *outError = "ブロックJSONの形式が不正です";
            }
            return false;
        }

        VoxelBlockAsset parsed;
        parsed.name = root.value("name", std::string{});
        if (parsed.name.empty()) {
            parsed.name = StripVoxelBlockExtension(PathUtils::PathToUtf8(filePath.filename()));
        }
        parsed.resolution = std::clamp(root.value("resolution", 16), kMinResolution, kMaxResolution);
        parsed.hasOrientation = root.value("hasOrientation", true);

        const auto& arr = root["voxels"];
        parsed.voxels.reserve(arr.size());
        for (const auto& item : arr) {
            if (!item.is_object()) {
                continue;
            }
            VoxelBlockCell cell;
            cell.coord.x = item.value("x", 0);
            cell.coord.y = item.value("y", 0);
            cell.coord.z = item.value("z", 0);
            if (cell.coord.x < 0 || cell.coord.x >= parsed.resolution ||
                cell.coord.y < 0 || cell.coord.y >= parsed.resolution ||
                cell.coord.z < 0 || cell.coord.z >= parsed.resolution) {
                continue;
            }
            cell.color.r = static_cast<uint8_t>(std::clamp(item.value("r", 200), 0, 255));
            cell.color.g = static_cast<uint8_t>(std::clamp(item.value("g", 200), 0, 255));
            cell.color.b = static_cast<uint8_t>(std::clamp(item.value("b", 200), 0, 255));
            parsed.voxels.push_back(cell);
        }

        outAsset = std::move(parsed);
        return true;
    }
    catch (const json::exception&) {
        if (outError) {
            *outError = "ブロックJSONの解析に失敗しました";
        }
        return false;
    }
}

ColorRGB ComputeRepresentativeColor(const VoxelBlockAsset& asset) {
    if (asset.voxels.empty()) {
        return { 180, 180, 180 };
    }
    uint64_t sumR = 0;
    uint64_t sumG = 0;
    uint64_t sumB = 0;
    for (const auto& cell : asset.voxels) {
        sumR += cell.color.r;
        sumG += cell.color.g;
        sumB += cell.color.b;
    }
    const uint64_t count = static_cast<uint64_t>(asset.voxels.size());
    return {
        static_cast<uint8_t>(sumR / count),
        static_cast<uint8_t>(sumG / count),
        static_cast<uint8_t>(sumB / count)
    };
}

} // namespace VoxelBlockAssetIO
} // namespace Core3D
