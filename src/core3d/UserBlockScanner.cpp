#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/UserBlockScanner.h"

#include "core3d/PathUtils.h"
#include <algorithm>

namespace Core3D {

std::string UserBlockScanner::ExtractCategoryFromRelativeSlash(const std::string& relSlash) {
    const size_t slashPos = relSlash.rfind('/');
    return (slashPos == std::string::npos) ? std::string{} : relSlash.substr(0, slashPos);
}

std::string UserBlockScanner::MakeVoxelBlockId(const std::string& relSlash) {
    return "user_voxel:" + VoxelBlockAssetIO::StripVoxelBlockExtension(relSlash);
}

std::string UserBlockScanner::MakeUserModelId(const std::string& relSlash) {
    return "user_model:" + relSlash;
}

UserBlockScanner::FileStamp UserBlockScanner::ReadFileStamp(const std::filesystem::directory_entry& entry) {
    std::error_code ec;
    const uintmax_t size = entry.file_size(ec);
    const uintmax_t safeSize = ec ? 0 : size;
    ec.clear();
    const auto writeTime = entry.last_write_time(ec);
    return { safeSize, ec ? 0 : writeTime.time_since_epoch().count() };
}

UserBlockScanner::FileStamp UserBlockScanner::ReadFileStamp(const std::filesystem::path& path) {
    std::error_code ec;
    const uintmax_t size = std::filesystem::file_size(path, ec);
    const uintmax_t safeSize = ec ? 0 : size;
    ec.clear();
    const auto writeTime = std::filesystem::last_write_time(path, ec);
    return { safeSize, ec ? 0 : writeTime.time_since_epoch().count() };
}

UserBlockScanner::CachedEntry UserBlockScanner::BuildVoxelEntryFromAsset(
    const std::string& relSlash,
    const std::string& fullPathUtf8,
    const std::filesystem::path& fullPath,
    const FileStamp& stamp,
    const VoxelBlockAsset& asset) {

    CachedEntry entry{ stamp, fullPathUtf8, BlockSourceKind::UserVoxel, true, {} };
    BlockDefinition& def = entry.definition;
    def.id = MakeVoxelBlockId(relSlash);
    def.displayName = asset.name.empty()
        ? VoxelBlockAssetIO::StripVoxelBlockExtension(PathUtils::PathToUtf8(fullPath.filename()))
        : asset.name;
    def.color = VoxelBlockAssetIO::ComputeRepresentativeColor(asset);
    def.hasOrientation = asset.hasOrientation;
    def.defaultModelPath = fullPathUtf8;
    def.sourceKind = BlockSourceKind::UserVoxel;
    def.category = ExtractCategoryFromRelativeSlash(relSlash);
    def.sourceFilePath = fullPathUtf8;
    def.footprint = asset.footprint.Sanitized();
    def.light = asset.light;
    def.hasEmissiveCells = std::any_of(
        asset.voxels.begin(), asset.voxels.end(),
        [](const VoxelBlockCell& c) { return c.emissive; });
    return entry;
}

UserBlockScanner::CachedEntry UserBlockScanner::BuildEntryFromDisk(
    const std::filesystem::path& fullPath,
    const std::string& relSlash,
    const std::string& fullPathUtf8,
    BlockSourceKind sourceKind,
    const FileStamp& stamp) {

    if (sourceKind == BlockSourceKind::UserVoxel) {
        VoxelBlockAsset asset;
        if (!VoxelBlockAssetIO::LoadFromJson(fullPath, asset)) {
            return { stamp, fullPathUtf8, sourceKind, false, {} };
        }
        return BuildVoxelEntryFromAsset(relSlash, fullPathUtf8, fullPath, stamp, asset);
    }

    CachedEntry entry{ stamp, fullPathUtf8, BlockSourceKind::UserModel, true, {} };
    BlockDefinition& def = entry.definition;
    def.id = MakeUserModelId(relSlash);
    def.displayName = PathUtils::PathToUtf8(fullPath.stem());
    def.color = { 230, 210, 140 };
    def.hasOrientation = true;
    def.defaultModelPath = fullPathUtf8;
    def.sourceKind = BlockSourceKind::UserModel;
    def.category = ExtractCategoryFromRelativeSlash(relSlash);
    def.sourceFilePath = fullPathUtf8;
    ModelPlacement::LoadSidecar(fullPath, def.modelTransform, &def.footprint);
    return entry;
}

UserBlockScanDelta UserBlockScanner::Scan(const std::filesystem::path& rootDir, bool reloadUnchanged) {
    UserBlockScanDelta delta;
    const uint64_t gen = ++m_scanGeneration;

    std::error_code iterEc;
    std::filesystem::recursive_directory_iterator it(
        rootDir, std::filesystem::directory_options::skip_permission_denied, iterEc);
    const std::filesystem::recursive_directory_iterator end;

    for (; !iterEc && it != end; it.increment(iterEc)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::filesystem::path fullPath = it->path();
        const bool isVoxel = VoxelBlockAssetIO::IsVoxelBlockFile(fullPath);
        const bool isModel = !isVoxel && PathUtils::IsSupportedModelExtension(fullPath);
        if (!isVoxel && !isModel) {
            continue;
        }

        const std::filesystem::path relPath = fullPath.lexically_relative(rootDir);
        if (relPath.empty()) {
            ++delta.skippedCount;
            continue;
        }

        const std::string relSlash = PathUtils::NormalizeRelativeSlashPath(relPath);
        const FileStamp stamp = ReadFileStamp(*it);
        const BlockSourceKind kind = isVoxel ? BlockSourceKind::UserVoxel : BlockSourceKind::UserModel;

        auto oldIt = m_entries.find(relSlash);
        CachedEntry* activeEntry = nullptr;
        if (!reloadUnchanged && oldIt != m_entries.end() &&
            oldIt->second.stamp == stamp && oldIt->second.sourceKind == kind) {
            oldIt->second.lastSeenGen = gen;
            activeEntry = &oldIt->second;
        }
        else {
            const std::string fullPathUtf8 = PathUtils::PathToUtf8(fullPath);
            const bool existed = (oldIt != m_entries.end());
            const bool stampOrKindChanged = existed &&
                (oldIt->second.stamp != stamp || oldIt->second.sourceKind != kind);
            if (!existed) {
                delta.changed = true;
            }
            else if (stampOrKindChanged) {
                delta.changed = true;
                delta.invalidatedModelPaths.push_back(oldIt->second.fullPathUtf8);
            }
            CachedEntry entry = BuildEntryFromDisk(fullPath, relSlash, fullPathUtf8, kind, stamp);
            entry.lastSeenGen = gen;
            if (reloadUnchanged) {
                if (!stampOrKindChanged || oldIt->second.fullPathUtf8 != fullPathUtf8) {
                    delta.invalidatedModelPaths.push_back(fullPathUtf8);
                }
                if (!stampOrKindChanged && existed &&
                    (entry.valid != oldIt->second.valid || entry.definition != oldIt->second.definition)) {
                    delta.changed = true;
                }
            }
            if (existed) {
                oldIt->second = std::move(entry);
                activeEntry = &oldIt->second;
            }
            else {
                activeEntry = &m_entries.emplace(relSlash, std::move(entry)).first->second;
            }
        }

        if (!activeEntry->valid) { ++delta.skippedCount; }
        else if (activeEntry->sourceKind == BlockSourceKind::UserVoxel) { ++delta.voxelBlockCount; }
        else { ++delta.modelBlockCount; }
    }

    for (auto entryIt = m_entries.begin(); entryIt != m_entries.end(); ) {
        if (entryIt->second.lastSeenGen != gen) {
            delta.changed = true;
            delta.invalidatedModelPaths.push_back(entryIt->second.fullPathUtf8);
            entryIt = m_entries.erase(entryIt);
        }
        else {
            ++entryIt;
        }
    }

    if (!m_hasScannedOnce) {
        delta.changed = true;
    }

    m_hasScannedOnce = true;
    m_voxelBlockCount = delta.voxelBlockCount;
    m_modelBlockCount = delta.modelBlockCount;
    return delta;
}

bool UserBlockScanner::UpsertVoxelBlockFile(
    const std::filesystem::path& rootDir,
    const std::filesystem::path& filePath,
    const VoxelBlockAsset& asset,
    std::string* outBlockId,
    std::string* outReplacedPathUtf8) {

    std::error_code relEc;
    const std::filesystem::path relPath = std::filesystem::relative(filePath, rootDir, relEc);
    if (relEc) {
        return false;
    }

    std::string effectiveKey = PathUtils::NormalizeRelativeSlashPath(relPath);
    std::string effectiveFullPathUtf8 = PathUtils::PathToUtf8(filePath);

    // Reconcile case-only variants on Windows NTFS (overwriting preserves existing on-disk filename casing).
    if (m_entries.find(effectiveKey) == m_entries.end()) {
        const std::string targetLower = PathUtils::ToLowerAscii(effectiveKey);
        for (const auto& [existingKey, existingEntry] : m_entries) {
            if (PathUtils::ToLowerAscii(existingKey) == targetLower) {
                if (outReplacedPathUtf8) {
                    *outReplacedPathUtf8 = existingEntry.fullPathUtf8;
                }
                effectiveKey = existingKey;
                effectiveFullPathUtf8 = existingEntry.fullPathUtf8;
                break;
            }
        }
    }

    const FileStamp stamp = ReadFileStamp(filePath);
    CachedEntry entry = BuildVoxelEntryFromAsset(
        effectiveKey, effectiveFullPathUtf8, filePath, stamp, asset);
    if (outBlockId) {
        *outBlockId = entry.definition.id;
    }

    m_entries[effectiveKey] = std::move(entry);
    RecountEntries();
    return true;
}

std::vector<BlockDefinition> UserBlockScanner::CollectSortedDefinitions() const {
    std::vector<BlockDefinition> userDefs;
    userDefs.reserve(m_entries.size());
    for (const auto& [relKey, entry] : m_entries) {
        if (entry.valid) {
            userDefs.push_back(entry.definition);
        }
    }

    std::sort(userDefs.begin(), userDefs.end(), [](const BlockDefinition& a, const BlockDefinition& b) {
        if (a.category != b.category) { return a.category < b.category; }
        if (a.sourceKind != b.sourceKind) { return static_cast<uint8_t>(a.sourceKind) < static_cast<uint8_t>(b.sourceKind); }
        if (a.displayName != b.displayName) { return a.displayName < b.displayName; }
        return a.id < b.id;
    });
    return userDefs;
}

void UserBlockScanner::RecountEntries() {
    m_voxelBlockCount = 0;
    m_modelBlockCount = 0;
    for (const auto& [relKey, entry] : m_entries) {
        if (!entry.valid) { continue; }
        if (entry.sourceKind == BlockSourceKind::UserVoxel) { ++m_voxelBlockCount; }
        else if (entry.sourceKind == BlockSourceKind::UserModel) { ++m_modelBlockCount; }
    }
}

} // namespace Core3D
