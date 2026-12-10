#include "core3d/JsonFileIO.h"

#include "core3d/PathUtils.h"
#include <fstream>
#include <iomanip>
#include <system_error>
#include <utility>

namespace Core3D {
namespace JsonFileIO {

bool WriteJsonFile(
    const std::filesystem::path& filePath,
    const nlohmann::json& root,
    const WriteOptions& options,
    std::string* outError) {

    if (options.createParentDirs) {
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
    }

    std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        if (outError) {
            *outError = "JSONファイルを開けませんでした";
        }
        return false;
    }

    if (options.indent >= 0) {
        ofs << std::setw(options.indent) << root;
    }
    else {
        ofs << root;
    }
    if (!ofs.good()) {
        if (outError) {
            *outError = "JSONファイルの書き込みに失敗しました";
        }
        return false;
    }
    return true;
}

bool WriteJsonFile(
    const std::string& filePathUtf8,
    const nlohmann::json& root,
    const WriteOptions& options,
    std::string* outError) {
    return WriteJsonFile(PathUtils::PathFromUtf8(filePathUtf8), root, options, outError);
}

bool ReadJsonFile(
    const std::filesystem::path& filePath,
    nlohmann::json& outRoot,
    const char* requiredArrayKey,
    std::string* outError) {

    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open()) {
        if (outError) {
            *outError = "JSONファイルを開けませんでした";
        }
        return false;
    }

    try {
        nlohmann::json parsed = nlohmann::json::parse(ifs);
        if (requiredArrayKey &&
            (!parsed.is_object() ||
             !parsed.contains(requiredArrayKey) ||
             !parsed[requiredArrayKey].is_array())) {
            if (outError) {
                *outError = "JSONの形式が不正です";
            }
            return false;
        }
        outRoot = std::move(parsed);
        return true;
    }
    catch (const nlohmann::json::exception&) {
        if (outError) {
            *outError = "JSONの解析に失敗しました";
        }
        return false;
    }
}

bool ReadJsonFile(
    const std::string& filePathUtf8,
    nlohmann::json& outRoot,
    const char* requiredArrayKey,
    std::string* outError) {
    return ReadJsonFile(PathUtils::PathFromUtf8(filePathUtf8), outRoot, requiredArrayKey, outError);
}

} // namespace JsonFileIO
} // namespace Core3D
