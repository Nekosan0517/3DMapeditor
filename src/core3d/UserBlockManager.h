#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelBlockAsset.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace Core3D {

struct UserBlockScanResult {
    bool changed = false;
    size_t voxelBlockCount = 0;
    size_t modelBlockCount = 0;
    size_t skippedCount = 0;
};

// Manages the portable <exe>/user_blocks/ directory, recursive auto-scanning, and voxel block persistence.
class UserBlockManager {
public:
    UserBlockManager();

    bool EnsureRootDirectory();
    const std::filesystem::path& GetRootDirectory() const { return m_rootDir; }
    std::string GetRootDirectoryUtf8() const;

    // Periodically checks user_blocks/ for added/modified/deleted assets and syncs BlockRegistry & ModelCache.
    // Set force=true to bypass the polling interval; set reloadUnchanged=true to re-parse even if timestamps match.
    UserBlockScanResult PollAndSync(
        BlockRegistry& registry,
        ModelCache& modelCache,
        bool force = false,
        bool reloadUnchanged = false);

    // Validates category & blockName and resolves target .vblock.json path inside user_blocks/.
    bool ResolveVoxelBlockPath(
        const std::string& category,
        const std::string& blockName,
        std::filesystem::path& outPath,
        std::string* outError = nullptr) const;

    bool DoesVoxelBlockExist(const std::string& category, const std::string& blockName) const;

    bool SaveVoxelBlock(
        const std::string& category,
        const VoxelBlockAsset& asset,
        BlockRegistry& registry,
        ModelCache& modelCache,
        std::string* outBlockId = nullptr,
        std::string* outSavedPathUtf8 = nullptr,
        std::string* outError = nullptr);

    bool LoadVoxelBlockFromFile(
        const std::string& filePathUtf8,
        VoxelBlockAsset& outAsset,
        std::string& outCategory,
        std::string* outError = nullptr) const;

    size_t GetVoxelBlockCount() const { return m_lastVoxelCount; }
    size_t GetModelBlockCount() const { return m_lastModelCount; }
    std::vector<std::string> GetExistingCategories(const BlockRegistry& registry) const;

private:
    struct FileStamp {
        uintmax_t fileSize = 0;
        int64_t writeTick = 0;
        std::string fullPathUtf8;

        bool operator==(const FileStamp& other) const {
            return fileSize == other.fileSize && writeTick == other.writeTick;
        }
        bool operator!=(const FileStamp& other) const {
            return !(*this == other);
        }
    };

    static bool IsSupportedExternalModelExtension(const std::filesystem::path& path);
    static std::string ExtractCategoryFromRelativePath(const std::filesystem::path& relPath);

    std::filesystem::path m_rootDir;
    std::unordered_map<std::string, FileStamp> m_knownFiles;
    std::chrono::steady_clock::time_point m_lastPollTime{};
    bool m_hasScannedOnce = false;
    size_t m_lastVoxelCount = 0;
    size_t m_lastModelCount = 0;
};

} // namespace Core3D
