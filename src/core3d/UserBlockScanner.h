#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/VoxelBlockAsset.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace Core3D {

struct UserBlockScanDelta {
    bool changed = false;
    std::vector<std::string> invalidatedModelPaths;
    size_t voxelBlockCount = 0;
    size_t modelBlockCount = 0;
    size_t skippedCount = 0;
};

// Recursively scans user_blocks/, tracks per-file stamps, and caches parsed BlockDefinitions
// so unchanged .vblock.json files are not re-parsed on subsequent scans or single-block saves.
class UserBlockScanner {
public:
    UserBlockScanDelta Scan(const std::filesystem::path& rootDir, bool reloadUnchanged = false);

    // Incrementally updates a single saved .vblock.json entry using its in-memory asset
    // without re-walking or re-parsing other files on disk.
    bool UpsertVoxelBlockFile(
        const std::filesystem::path& rootDir,
        const std::filesystem::path& filePath,
        const VoxelBlockAsset& asset,
        std::string* outBlockId = nullptr,
        std::string* outReplacedPathUtf8 = nullptr);

    std::vector<BlockDefinition> CollectSortedDefinitions() const;

    bool HasScannedOnce() const { return m_hasScannedOnce; }
    size_t GetVoxelBlockCount() const { return m_voxelBlockCount; }
    size_t GetModelBlockCount() const { return m_modelBlockCount; }

    static std::string ExtractCategoryFromRelativeSlash(const std::string& relSlash);
    static std::string MakeVoxelBlockId(const std::string& relSlash);
    static std::string MakeUserModelId(const std::string& relSlash);

private:
    struct FileStamp {
        uintmax_t fileSize = 0;
        int64_t writeTick = 0;

        bool operator==(const FileStamp&) const = default;
    };

    struct CachedEntry {
        FileStamp stamp{};
        std::string fullPathUtf8;
        BlockSourceKind sourceKind = BlockSourceKind::UserVoxel;
        bool valid = false;
        uint64_t lastSeenGen = 0;
        BlockDefinition definition;
    };

    static FileStamp ReadFileStamp(const std::filesystem::directory_entry& entry);
    static FileStamp ReadFileStamp(const std::filesystem::path& path);
    static CachedEntry BuildVoxelEntryFromAsset(
        const std::string& relSlash,
        const std::string& fullPathUtf8,
        const std::filesystem::path& fullPath,
        const FileStamp& stamp,
        const VoxelBlockAsset& asset);
    static CachedEntry BuildEntryFromDisk(
        const std::filesystem::path& fullPath,
        const std::string& relSlash,
        const std::string& fullPathUtf8,
        BlockSourceKind sourceKind,
        const FileStamp& stamp);

    void RecountEntries();

    std::unordered_map<std::string, CachedEntry> m_entries;
    uint64_t m_scanGeneration = 0;
    bool m_hasScannedOnce = false;
    size_t m_voxelBlockCount = 0;
    size_t m_modelBlockCount = 0;
};

} // namespace Core3D
