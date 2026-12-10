#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace Core3D {
namespace JsonFileIO {

struct WriteOptions {
    int indent = -1;               // -1 = compact, >= 0 = pretty-print indentation spaces
    bool createParentDirs = false;
};

// Writes a JSON document to disk (UTF-8 path or std::filesystem::path).
bool WriteJsonFile(
    const std::filesystem::path& filePath,
    const nlohmann::json& root,
    const WriteOptions& options = {},
    std::string* outError = nullptr);

bool WriteJsonFile(
    const std::string& filePathUtf8,
    const nlohmann::json& root,
    const WriteOptions& options = {},
    std::string* outError = nullptr);

// Reads and parses a JSON file from disk.
// When requiredArrayKey is non-null, validates root is an object containing that array key.
bool ReadJsonFile(
    const std::filesystem::path& filePath,
    nlohmann::json& outRoot,
    const char* requiredArrayKey = nullptr,
    std::string* outError = nullptr);

bool ReadJsonFile(
    const std::string& filePathUtf8,
    nlohmann::json& outRoot,
    const char* requiredArrayKey = nullptr,
    std::string* outError = nullptr);

} // namespace JsonFileIO
} // namespace Core3D
