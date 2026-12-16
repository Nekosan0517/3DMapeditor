#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelBlockAsset.h"

#include "core3d/JsonFileIO.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <nlohmann/json.hpp>

namespace Core3D {
namespace VoxelBlockAssetIO {

namespace {
using json = nlohmann::json;
} // namespace

bool IsVoxelBlockFile(const std::filesystem::path& path) {
    static constexpr std::wstring_view kExtW = L".vblock.json";
    const std::filesystem::path fileName = path.filename();
    const auto& nativeName = fileName.native();
    if (nativeName.size() < kExtW.size()) {
        return false;
    }
    const size_t offset = nativeName.size() - kExtW.size();
    for (size_t i = 0; i < kExtW.size(); ++i) {
        wchar_t c = nativeName[offset + i];
        if (c >= L'A' && c <= L'Z') {
            c = static_cast<wchar_t>(c - L'A' + L'a');
        }
        if (c != kExtW[i]) {
            return false;
        }
    }
    return true;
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

    json root;
    root["format"] = "3d-voxel-block";
    root["version"] = 1;
    root["name"] = asset.name;
    root["resolution"] = std::clamp(asset.resolution, kMinResolution, kMaxResolution);
    const BlockFootprint fp = asset.footprint.Sanitized();
    if (!fp.IsUnit()) {
        root["footprint"] = { fp.x, fp.y, fp.z };
    }
    root["hasOrientation"] = asset.hasOrientation;
    const bool hasEmissiveCell = std::any_of(
        asset.voxels.begin(), asset.voxels.end(),
        [](const VoxelBlockCell& c) { return c.emissive; });
    if (asset.light.enabled || hasEmissiveCell) {
        const BlockLightSpec light = SanitizeBlockLightSpec(asset.light);
        root["light"] = {
            { "enabled", asset.light.enabled },
            { "color", { light.color.r, light.color.g, light.color.b } },
            { "intensity", light.intensity },
            { "range", light.range }
        };
    }

    json voxelArray = json::array();
    for (const auto& cell : asset.voxels) {
        json entry = {
            { "x", cell.coord.x },
            { "y", cell.coord.y },
            { "z", cell.coord.z },
            { "r", cell.color.r },
            { "g", cell.color.g },
            { "b", cell.color.b }
        };
        if (cell.emissive) {
            entry["emissive"] = true;
        }
        voxelArray.push_back(std::move(entry));
    }
    root["voxels"] = std::move(voxelArray);

    return JsonFileIO::WriteJsonFile(filePath, root, { -1, true }, outError);
}

bool LoadFromJson(
    const std::filesystem::path& filePath,
    VoxelBlockAsset& outAsset,
    std::string* outError) {

    json root;
    if (!JsonFileIO::ReadJsonFile(filePath, root, "voxels", outError)) {
        return false;
    }

    try {
        VoxelBlockAsset parsed;
        parsed.name = root.value("name", std::string{});
        if (parsed.name.empty()) {
            parsed.name = StripVoxelBlockExtension(PathUtils::PathToUtf8(filePath.filename()));
        }
        parsed.resolution = std::clamp(root.value("resolution", 16), kMinResolution, kMaxResolution);
        if (root.contains("footprint") && root["footprint"].is_array() && root["footprint"].size() >= 3) {
            const auto& fp = root["footprint"];
            if (fp[0].is_number_integer() && fp[1].is_number_integer() && fp[2].is_number_integer()) {
                constexpr int kMaxFp = static_cast<int>((std::numeric_limits<uint16_t>::max)());
                parsed.footprint.x = static_cast<uint16_t>(std::clamp(fp[0].get<int>(), 1, kMaxFp));
                parsed.footprint.y = static_cast<uint16_t>(std::clamp(fp[1].get<int>(), 1, kMaxFp));
                parsed.footprint.z = static_cast<uint16_t>(std::clamp(fp[2].get<int>(), 1, kMaxFp));
            }
        }
        parsed.hasOrientation = root.value("hasOrientation", true);
        if (root.contains("light") && root["light"].is_object()) {
            const auto& lightObj = root["light"];
            BlockLightSpec light;
            light.enabled = lightObj.value("enabled", false);
            if (lightObj.contains("color") && lightObj["color"].is_array() && lightObj["color"].size() >= 3) {
                const auto& c = lightObj["color"];
                if (c[0].is_number() && c[1].is_number() && c[2].is_number()) {
                    light.color.r = static_cast<uint8_t>(std::clamp(c[0].get<int>(), 0, 255));
                    light.color.g = static_cast<uint8_t>(std::clamp(c[1].get<int>(), 0, 255));
                    light.color.b = static_cast<uint8_t>(std::clamp(c[2].get<int>(), 0, 255));
                }
            }
            light.intensity = lightObj.value("intensity", light.intensity);
            light.range = lightObj.value("range", light.range);
            parsed.light = SanitizeBlockLightSpec(light);
        }

        const BlockFootprint fp = parsed.footprint.Sanitized();
        const int64_t dimX = static_cast<int64_t>(parsed.resolution) * fp.x;
        const int64_t dimY = static_cast<int64_t>(parsed.resolution) * fp.y;
        const int64_t dimZ = static_cast<int64_t>(parsed.resolution) * fp.z;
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
            if (cell.coord.x < 0 || static_cast<int64_t>(cell.coord.x) >= dimX ||
                cell.coord.y < 0 || static_cast<int64_t>(cell.coord.y) >= dimY ||
                cell.coord.z < 0 || static_cast<int64_t>(cell.coord.z) >= dimZ) {
                continue;
            }
            cell.color.r = static_cast<uint8_t>(std::clamp(item.value("r", 200), 0, 255));
            cell.color.g = static_cast<uint8_t>(std::clamp(item.value("g", 200), 0, 255));
            cell.color.b = static_cast<uint8_t>(std::clamp(item.value("b", 200), 0, 255));
            cell.emissive = item.value("emissive", false);
            parsed.voxels.push_back(cell);
        }

        outAsset = std::move(parsed);
        return true;
    }
    catch (const nlohmann::json::exception& e) {
        if (outError) {
            *outError = std::string("ブロックJSONの形式が不正です: ") + e.what();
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
