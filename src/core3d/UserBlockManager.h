#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/UserBlockScanner.h"
#include "core3d/VoxelBlockAsset.h"
#include <chrono>
#include <filesystem>
#include <string>

namespace Core3D {

struct UserBlockScanResult {
    bool changed = false;
    size_t voxelBlockCount = 0;
    size_t modelBlockCount = 0;
    size_t skippedCount = 0;
};

// Manages the portable <exe>/user_blocks/ directory, periodic scan orchestration,
// ModelCache/BlockRegistry synchronization, and voxel block persistence.
class UserBlockManager {
public:
    static constexpr const char* kRootFolderName = "user_blocks";

    UserBlockManager();

    bool EnsureRootDirectory();
    const std::filesystem::path& GetRootDirectory() const { return m_rootDir; }
    std::string GetRootDirectoryUtf8() const;

    // Returns true if the periodic auto-scan interval has elapsed (or no scan has run yet).
    bool IsPollDue() const;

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

    // Builds the display-friendly relative save path preview (e.g. "user_blocks/cat/name.vblock.json").
    std::string BuildPreviewRelativeSavePath(
        const std::string& category,
        const std::string& blockName) const;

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

    size_t GetVoxelBlockCount() const { return m_scanner.GetVoxelBlockCount(); }
    size_t GetModelBlockCount() const { return m_scanner.GetModelBlockCount(); }

private:
    std::filesystem::path m_rootDir;
    UserBlockScanner m_scanner;
    std::chrono::steady_clock::time_point m_lastPollTime{};
};

} // namespace Core3D
