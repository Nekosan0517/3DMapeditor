#include "core3d/MapJsonSerializer.h"

#include "core3d/JsonFileIO.h"
#include <algorithm>
#include <limits>
#include <nlohmann/json.hpp>

namespace Core3D {

using json = nlohmann::json;

bool MapJsonSerializer::SaveVoxelMap(const std::string& filePath, const VoxelMap& voxelMap) {
    json root;
    root["format"] = "3d-voxel-grid";
    root["version"] = 1;
    root["voxelSize"] = voxelMap.GetVoxelSize();
    root["chunkSize"] = VoxelMap::CHUNK_SIZE;
    root["blocks"] = json::array();

    for (const auto& [coord, block] : voxelMap.GetBlockMap()) {
        json item = {
            { "x", block.coord.x },
            { "y", block.coord.y },
            { "z", block.coord.z },
            { "blockId", block.blockId },
            { "hasOrientation", block.hasOrientation }
        };

        if (!block.modelPath.empty()) {
            item["modelPath"] = block.modelPath;
        }
        const BlockFootprint fp = block.footprint.Sanitized();
        if (!fp.IsUnit()) {
            item["footprint"] = { fp.x, fp.y, fp.z };
        }
        if (block.hasOrientation || block.facing != BlockFacing::North || block.quarterTurn != BlockQuarterTurn::Deg0) {
            item["facing"] = FacingToString(block.facing);
            item["rotationDeg"] = QuarterTurnToDegrees(block.quarterTurn);
        }
        if (block.useCustomColor) {
            item["useCustomColor"] = true;
            item["customColor"] = { block.customColor.r, block.customColor.g, block.customColor.b };
        }
        if (!block.metadata.empty()) {
            json metaObj = json::object();
            for (const auto& [k, v] : block.metadata) {
                metaObj[k] = v;
            }
            item["metadata"] = std::move(metaObj);
        }

        root["blocks"].push_back(std::move(item));
    }

    return JsonFileIO::WriteJsonFile(filePath, root, { 2, false });
}

bool MapJsonSerializer::LoadVoxelMap(const std::string& filePath, VoxelMap& outVoxelMap) {
    json root;
    if (!JsonFileIO::ReadJsonFile(filePath, root, "blocks")) {
        return false;
    }

    try {
        const auto& blocks = root["blocks"];
        outVoxelMap.Clear();
        outVoxelMap.SetVoxelSize(root.value("voxelSize", 1.0f));
        outVoxelMap.Reserve(blocks.size());

        for (const auto& item : blocks) {
            if (!item.is_object()) {
                continue;
            }
            VoxelBlock block;
            block.coord.x = item.value("x", 0);
            block.coord.y = item.value("y", 0);
            block.coord.z = item.value("z", 0);
            block.blockId = item.value("blockId", std::string{});
            block.modelPath = item.value("modelPath", std::string{});
            block.hasOrientation = item.value("hasOrientation", false);
            if (item.contains("footprint") && item["footprint"].is_array() && item["footprint"].size() >= 3) {
                const auto& fp = item["footprint"];
                if (fp[0].is_number_integer() && fp[1].is_number_integer() && fp[2].is_number_integer()) {
                    constexpr int kMaxFp = static_cast<int>((std::numeric_limits<uint16_t>::max)());
                    block.footprint.x = static_cast<uint16_t>(std::clamp(fp[0].get<int>(), 1, kMaxFp));
                    block.footprint.y = static_cast<uint16_t>(std::clamp(fp[1].get<int>(), 1, kMaxFp));
                    block.footprint.z = static_cast<uint16_t>(std::clamp(fp[2].get<int>(), 1, kMaxFp));
                }
            }
            block.facing = StringToFacing(item.value("facing", std::string("north")));
            block.quarterTurn = DegreesToQuarterTurn(item.value("rotationDeg", 0));
            block.useCustomColor = item.value("useCustomColor", false);
            if (block.useCustomColor && item.contains("customColor") &&
                item["customColor"].is_array() && item["customColor"].size() >= 3) {
                const auto& cc = item["customColor"];
                if (cc[0].is_number() && cc[1].is_number() && cc[2].is_number()) {
                    block.customColor.r = static_cast<uint8_t>(std::clamp(cc[0].get<int>(), 0, 255));
                    block.customColor.g = static_cast<uint8_t>(std::clamp(cc[1].get<int>(), 0, 255));
                    block.customColor.b = static_cast<uint8_t>(std::clamp(cc[2].get<int>(), 0, 255));
                }
            }

            if (item.contains("metadata") && item["metadata"].is_object()) {
                for (auto it = item["metadata"].begin(); it != item["metadata"].end(); ++it) {
                    if (it.value().is_string()) {
                        block.metadata.emplace_back(it.key(), it.value().get<std::string>());
                    }
                }
            }

            outVoxelMap.LoadBlockBulk(std::move(block));
        }
        outVoxelMap.FinishBulkLoad();
        return true;
    }
    catch (const nlohmann::json::exception&) {
        outVoxelMap.Clear();
        return false;
    }
}

} // namespace Core3D
