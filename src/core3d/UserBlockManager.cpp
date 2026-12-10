#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/UserBlockManager.h"

#include "core3d/PathUtils.h"
#include <algorithm>
#include <array>
#include <set>

namespace Core3D {

namespace {

constexpr auto kAutoScanInterval = std::chrono::milliseconds(2000);

std::string MakeVoxelBlockId(const std::string& relSlashPath) {
    return "user_voxel:" + VoxelBlockAssetIO::StripVoxelBlockExtension(relSlashPath);
}

std::string MakeUserModelId(const std::string& relSlashPath) {
    return "user_model:" + relSlashPath;
}

} // namespace

UserBlockManager::UserBlockManager()
    : m_rootDir(PathUtils::GetExecutableDirectory() / L"user_blocks") {
    EnsureRootDirectory();
}

bool UserBlockManager::EnsureRootDirectory() {
    std::error_code ec;
    if (std::filesystem::exists(m_rootDir, ec)) {
        return std::filesystem::is_directory(m_rootDir, ec);
    }
    return std::filesystem::create_directories(m_rootDir, ec);
}

std::string UserBlockManager::GetRootDirectoryUtf8() const {
    return PathUtils::PathToUtf8(m_rootDir);
}

bool UserBlockManager::IsSupportedExternalModelExtension(const std::filesystem::path& path) {
    const std::string ext = PathUtils::ToLowerAscii(PathUtils::PathToUtf8(path.extension()));
    static constexpr std::array<const char*, 8> kSupported = {
        ".fbx", ".gltf", ".glb", ".obj", ".dae", ".ply", ".stl", ".3ds"
    };
    return std::find(kSupported.begin(), kSupported.end(), ext) != kSupported.end();
}

std::string UserBlockManager::ExtractCategoryFromRelativePath(const std::filesystem::path& relPath) {
    const std::filesystem::path parent = relPath.parent_path();
    if (parent.empty()) {
        return {};
    }
    return PathUtils::NormalizeRelativeSlashPath(parent);
}

UserBlockScanResult UserBlockManager::PollAndSync(
    BlockRegistry& registry,
    ModelCache& modelCache,
    bool force,
    bool reloadUnchanged) {

    UserBlockScanResult result;
    result.voxelBlockCount = m_lastVoxelCount;
    result.modelBlockCount = m_lastModelCount;

    const auto now = std::chrono::steady_clock::now();
    if (!force && m_hasScannedOnce && (now - m_lastPollTime) < kAutoScanInterval) {
        return result;
    }
    m_lastPollTime = now;

    if (!EnsureRootDirectory()) {
        return result;
    }

    std::unordered_map<std::string, FileStamp> currentFiles;
    std::vector<std::filesystem::path> discoveredPaths;

    std::error_code iterEc;
    std::filesystem::recursive_directory_iterator it(
        m_rootDir,
        std::filesystem::directory_options::skip_permission_denied,
        iterEc);
    std::filesystem::recursive_directory_iterator end;

    while (!iterEc && it != end) {
        std::error_code entryEc;
        const bool isFile = it->is_regular_file(entryEc);
        if (!entryEc && isFile) {
            const std::filesystem::path fullPath = it->path();
            const bool isVoxel = VoxelBlockAssetIO::IsVoxelBlockFile(fullPath);
            const bool isModel = !isVoxel && IsSupportedExternalModelExtension(fullPath);
            if (isVoxel || isModel) {
                std::error_code relEc;
                const std::filesystem::path relPath = std::filesystem::relative(fullPath, m_rootDir, relEc);
                if (!relEc) {
                    const std::string relSlash = PathUtils::NormalizeRelativeSlashPath(relPath);
                    FileStamp stamp;
                    stamp.fileSize = it->file_size(entryEc);
                    const auto writeTime = it->last_write_time(entryEc);
                    stamp.writeTick = entryEc ? 0 : writeTime.time_since_epoch().count();
                    stamp.fullPathUtf8 = PathUtils::PathToUtf8(fullPath);
                    currentFiles[relSlash] = std::move(stamp);
                    discoveredPaths.push_back(fullPath);
                }
            }
        }
        it.increment(iterEc);
    }

    bool changed = !m_hasScannedOnce || (currentFiles.size() != m_knownFiles.size());
    for (const auto& [relKey, oldStamp] : m_knownFiles) {
        auto found = currentFiles.find(relKey);
        if (found == currentFiles.end()) {
            changed = true;
            modelCache.Invalidate(oldStamp.fullPathUtf8);
        }
        else if (found->second != oldStamp) {
            changed = true;
            modelCache.Invalidate(found->second.fullPathUtf8);
        }
    }
    if (!changed) {
        for (const auto& [relKey, newStamp] : currentFiles) {
            if (m_knownFiles.find(relKey) == m_knownFiles.end()) {
                changed = true;
                break;
            }
        }
    }

    if (!changed && !reloadUnchanged) {
        return result;
    }

    std::vector<BlockDefinition> userDefs;
    userDefs.reserve(discoveredPaths.size());
    size_t voxelCount = 0;
    size_t modelCount = 0;
    size_t skippedCount = 0;

    for (const auto& fullPath : discoveredPaths) {
        std::error_code relEc;
        const std::filesystem::path relPath = std::filesystem::relative(fullPath, m_rootDir, relEc);
        if (relEc) {
            ++skippedCount;
            continue;
        }
        const std::string relSlash = PathUtils::NormalizeRelativeSlashPath(relPath);
        const std::string category = ExtractCategoryFromRelativePath(relPath);
        const std::string fullPathUtf8 = PathUtils::PathToUtf8(fullPath);

        if (VoxelBlockAssetIO::IsVoxelBlockFile(fullPath)) {
            VoxelBlockAsset asset;
            if (!VoxelBlockAssetIO::LoadFromJson(fullPath, asset)) {
                ++skippedCount;
                continue;
            }

            BlockDefinition def;
            def.id = MakeVoxelBlockId(relSlash);
            def.displayName = asset.name.empty()
                ? VoxelBlockAssetIO::StripVoxelBlockExtension(PathUtils::PathToUtf8(fullPath.filename()))
                : asset.name;
            def.color = VoxelBlockAssetIO::ComputeRepresentativeColor(asset);
            def.hasOrientation = asset.hasOrientation;
            def.defaultModelPath = fullPathUtf8;
            def.sourceKind = BlockSourceKind::UserVoxel;
            def.category = category;
            def.sourceFilePath = fullPathUtf8;
            userDefs.push_back(std::move(def));
            ++voxelCount;
        }
        else {
            BlockDefinition def;
            def.id = MakeUserModelId(relSlash);
            def.displayName = PathUtils::PathToUtf8(fullPath.stem());
            def.color = { 230, 210, 140 };
            def.hasOrientation = true;
            def.defaultModelPath = fullPathUtf8;
            def.sourceKind = BlockSourceKind::UserModel;
            def.category = category;
            def.sourceFilePath = fullPathUtf8;
            userDefs.push_back(std::move(def));
            ++modelCount;
        }
    }

    std::sort(userDefs.begin(), userDefs.end(), [](const BlockDefinition& a, const BlockDefinition& b) {
        if (a.category != b.category) {
            return a.category < b.category;
        }
        if (a.sourceKind != b.sourceKind) {
            return static_cast<uint8_t>(a.sourceKind) < static_cast<uint8_t>(b.sourceKind);
        }
        if (a.displayName != b.displayName) {
            return a.displayName < b.displayName;
        }
        return a.id < b.id;
    });

    registry.SyncUserBlocks(userDefs);
    m_knownFiles = std::move(currentFiles);
    m_hasScannedOnce = true;
    m_lastVoxelCount = voxelCount;
    m_lastModelCount = modelCount;

    result.changed = changed;
    result.voxelBlockCount = voxelCount;
    result.modelBlockCount = modelCount;
    result.skippedCount = skippedCount;
    return result;
}

bool UserBlockManager::ResolveVoxelBlockPath(
    const std::string& category,
    const std::string& blockName,
    std::filesystem::path& outPath,
    std::string* outError) const {

    const std::string normalizedName = PathUtils::NormalizeBlockName(blockName);
    if (!PathUtils::IsValidBlockName(normalizedName, outError)) {
        return false;
    }
    if (!PathUtils::IsValidSubfolderPath(category, outError)) {
        return false;
    }

    std::filesystem::path target = m_rootDir;
    const std::string normalizedCategory = PathUtils::NormalizeSubfolderInput(category);
    if (!normalizedCategory.empty()) {
        target /= PathUtils::PathFromUtf8(normalizedCategory);
    }
    target /= PathUtils::PathFromUtf8(normalizedName + VoxelBlockAssetIO::kExtension);
    outPath = std::move(target);
    return true;
}

bool UserBlockManager::DoesVoxelBlockExist(
    const std::string& category,
    const std::string& blockName) const {

    std::filesystem::path target;
    if (!ResolveVoxelBlockPath(category, blockName, target)) {
        return false;
    }
    std::error_code ec;
    return std::filesystem::exists(target, ec);
}

bool UserBlockManager::SaveVoxelBlock(
    const std::string& category,
    const VoxelBlockAsset& asset,
    BlockRegistry& registry,
    ModelCache& modelCache,
    std::string* outBlockId,
    std::string* outSavedPathUtf8,
    std::string* outError) {

    if (!EnsureRootDirectory()) {
        if (outError) {
            *outError = "user_blocks フォルダの作成に失敗しました";
        }
        return false;
    }

    std::filesystem::path targetPath;
    if (!ResolveVoxelBlockPath(category, asset.name, targetPath, outError)) {
        return false;
    }

    if (!VoxelBlockAssetIO::SaveToJson(targetPath, asset, outError)) {
        return false;
    }

    const std::string savedPathUtf8 = PathUtils::PathToUtf8(targetPath);
    modelCache.Invalidate(savedPathUtf8);
    PollAndSync(registry, modelCache, true);

    std::error_code relEc;
    const std::filesystem::path relPath = std::filesystem::relative(targetPath, m_rootDir, relEc);
    if (outBlockId && !relEc) {
        *outBlockId = MakeVoxelBlockId(PathUtils::NormalizeRelativeSlashPath(relPath));
    }
    if (outSavedPathUtf8) {
        *outSavedPathUtf8 = savedPathUtf8;
    }
    return true;
}

bool UserBlockManager::LoadVoxelBlockFromFile(
    const std::string& filePathUtf8,
    VoxelBlockAsset& outAsset,
    std::string& outCategory,
    std::string* outError) const {

    const std::filesystem::path fullPath = PathUtils::PathFromUtf8(filePathUtf8);
    if (!VoxelBlockAssetIO::LoadFromJson(fullPath, outAsset, outError)) {
        return false;
    }

    std::error_code relEc;
    const std::filesystem::path relPath = std::filesystem::relative(fullPath, m_rootDir, relEc);
    if (!relEc) {
        outCategory = ExtractCategoryFromRelativePath(relPath);
    }
    else {
        outCategory.clear();
    }
    return true;
}

std::vector<std::string> UserBlockManager::GetExistingCategories(const BlockRegistry& registry) const {
    std::set<std::string> unique;
    for (const auto& def : registry.GetAll()) {
        if ((def.sourceKind == BlockSourceKind::UserVoxel ||
             def.sourceKind == BlockSourceKind::UserModel) &&
            !def.category.empty()) {
            unique.insert(def.category);
        }
    }
    return std::vector<std::string>(unique.begin(), unique.end());
}

} // namespace Core3D
