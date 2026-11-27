#include "core3d/MapJsonSerializer.h"

#include <fstream>
#include <nlohmann/json.hpp>

namespace Core3D {

using json = nlohmann::json;

bool MapJsonSerializer::SaveLegacyBlocks(const std::string& filePath, const std::vector<BlockData>& blocks) {
    json root;
    root["format"] = "2d-legacy";
    root["version"] = 1;
    root["blocks"] = json::array();

    for (const auto& block : blocks) {
        root["blocks"].push_back({
            { "gridX", block.gridX },
            { "gridY", block.gridY },
            { "layer", block.layer },
            { "sprite", block.spriteFilename }
        });
    }

    std::ofstream ofs(filePath);
    if (!ofs.is_open()) {
        return false;
    }
    ofs << root.dump(2);
    return ofs.good();
}

bool MapJsonSerializer::LoadLegacyBlocks(const std::string& filePath, std::vector<BlockData>& outBlocks) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        return false;
    }

    try {
        json root = json::parse(ifs);
        if (!root.contains("blocks") || !root["blocks"].is_array()) {
            return false;
        }

        outBlocks.clear();
        for (const auto& item : root["blocks"]) {
            BlockData data;
            data.gridX = item.value("gridX", 0);
            data.gridY = item.value("gridY", 0);
            data.layer = item.value("layer", 0);
            data.spriteFilename = item.value("sprite", std::string{});
            outBlocks.push_back(std::move(data));
        }
        return true;
    }
    catch (const json::exception&) {
        return false;
    }
}

bool MapJsonSerializer::SaveVoxelMap(const std::string& filePath, const VoxelMap& voxelMap) {
    json root;
    root["format"] = "3d-voxel-grid";
    root["version"] = 1;
    root["voxelSize"] = voxelMap.GetVoxelSize();
    root["chunkSize"] = VoxelMap::CHUNK_SIZE;
    root["blocks"] = json::array();

    for (const auto& block : voxelMap.GetAllBlocks()) {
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
        if (block.hasOrientation || block.facing != BlockFacing::North || block.quarterTurn != BlockQuarterTurn::Deg0) {
            item["facing"] = FacingToString(block.facing);
            item["rotationDeg"] = QuarterTurnToDegrees(block.quarterTurn);
        }
        if (!block.metadata.empty()) {
            item["metadata"] = block.metadata;
        }

        root["blocks"].push_back(std::move(item));
    }

    std::ofstream ofs(filePath);
    if (!ofs.is_open()) {
        return false;
    }
    ofs << root.dump(2);
    return ofs.good();
}

bool MapJsonSerializer::LoadVoxelMap(const std::string& filePath, VoxelMap& outVoxelMap) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        return false;
    }

    try {
        json root = json::parse(ifs);
        if (!root.contains("blocks") || !root["blocks"].is_array()) {
            return false;
        }

        outVoxelMap.Clear();
        outVoxelMap.SetVoxelSize(root.value("voxelSize", 1.0f));

        for (const auto& item : root["blocks"]) {
            VoxelBlock block;
            block.coord.x = item.value("x", 0);
            block.coord.y = item.value("y", 0);
            block.coord.z = item.value("z", 0);
            block.blockId = item.value("blockId", std::string{});
            block.modelPath = item.value("modelPath", std::string{});
            block.hasOrientation = item.value("hasOrientation", false);
            block.facing = StringToFacing(item.value("facing", std::string("north")));
            block.quarterTurn = DegreesToQuarterTurn(item.value("rotationDeg", 0));

            if (item.contains("metadata") && item["metadata"].is_object()) {
                for (auto it = item["metadata"].begin(); it != item["metadata"].end(); ++it) {
                    if (it.value().is_string()) {
                        block.metadata[it.key()] = it.value().get<std::string>();
                    }
                }
            }

            outVoxelMap.SetBlock(block);
        }
        return true;
    }
    catch (const json::exception&) {
        return false;
    }
}

bool MapJsonSerializer::SaveScene3D(const std::string& filePath, const std::vector<SceneObject3D>& objects) {
    json root;
    root["format"] = "3d-scene";
    root["version"] = 1;
    root["objects"] = json::array();

    for (const auto& obj : objects) {
        root["objects"].push_back({
            { "id", obj.id },
            { "name", obj.name },
            { "modelPath", obj.modelPath },
            { "position", obj.position },
            { "rotationDeg", obj.rotationDeg },
            { "scale", obj.scale },
            { "layer", obj.layer }
        });
    }

    std::ofstream ofs(filePath);
    if (!ofs.is_open()) {
        return false;
    }
    ofs << root.dump(2);
    return ofs.good();
}

bool MapJsonSerializer::LoadScene3D(const std::string& filePath, std::vector<SceneObject3D>& outObjects) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        return false;
    }

    try {
        json root = json::parse(ifs);
        if (!root.contains("objects") || !root["objects"].is_array()) {
            return false;
        }

        outObjects.clear();
        for (const auto& item : root["objects"]) {
            SceneObject3D obj;
            obj.id = item.value("id", std::string{});
            obj.name = item.value("name", std::string{});
            obj.modelPath = item.value("modelPath", std::string{});
            obj.position = item.value("position", std::array<float, 3>{ 0.0f, 0.0f, 0.0f });
            obj.rotationDeg = item.value("rotationDeg", std::array<float, 3>{ 0.0f, 0.0f, 0.0f });
            obj.scale = item.value("scale", std::array<float, 3>{ 1.0f, 1.0f, 1.0f });
            obj.layer = item.value("layer", 0);
            outObjects.push_back(std::move(obj));
        }
        return true;
    }
    catch (const json::exception&) {
        return false;
    }
}

} // namespace Core3D
