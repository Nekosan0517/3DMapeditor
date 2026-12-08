#include "core3d/MapJsonSerializer.h"

#include "core3d/PathUtils.h"
#include <fstream>
#include <nlohmann/json.hpp>

namespace Core3D {

using json = nlohmann::json;

namespace {

// Side effect: writes/overwrites JSON file on disk at filePath (UTF-8 path).
bool WriteJsonFile(const std::string& filePath, const json& root) {
    std::ofstream ofs(PathUtils::PathFromUtf8(filePath), std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }
    ofs << root.dump(2);
    return ofs.good();
}

// Side effect: reads JSON file from disk at filePath (UTF-8 path) and writes parsed object into outRoot.
bool ReadJsonFileWithArray(const std::string& filePath, const char* requiredArrayKey, json& outRoot) {
    std::ifstream ifs(PathUtils::PathFromUtf8(filePath), std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }

    try {
        json parsed = json::parse(ifs);
        if (!parsed.contains(requiredArrayKey) || !parsed[requiredArrayKey].is_array()) {
            return false;
        }
        outRoot = std::move(parsed);
        return true;
    }
    catch (const json::exception&) {
        return false;
    }
}

} // namespace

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
        if (block.hasOrientation || block.facing != BlockFacing::North || block.quarterTurn != BlockQuarterTurn::Deg0) {
            item["facing"] = FacingToString(block.facing);
            item["rotationDeg"] = QuarterTurnToDegrees(block.quarterTurn);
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

    return WriteJsonFile(filePath, root);
}

bool MapJsonSerializer::LoadVoxelMap(const std::string& filePath, VoxelMap& outVoxelMap) {
    json root;
    if (!ReadJsonFileWithArray(filePath, "blocks", root)) {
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
                    block.metadata.emplace_back(it.key(), it.value().get<std::string>());
                }
            }
        }

        outVoxelMap.SetBlock(block);
    }
    return true;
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

    return WriteJsonFile(filePath, root);
}

bool MapJsonSerializer::LoadScene3D(const std::string& filePath, std::vector<SceneObject3D>& outObjects) {
    json root;
    if (!ReadJsonFileWithArray(filePath, "objects", root)) {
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

} // namespace Core3D
