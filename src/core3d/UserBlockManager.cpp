#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/UserBlockManager.h"

#include "core3d/BlockNameValidator.h"
#include "core3d/PathUtils.h"

namespace Core3D {

namespace {

constexpr auto kAutoScanInterval = std::chrono::milliseconds(2000);

} // namespace

UserBlockManager::UserBlockManager()
    : m_rootDir(PathUtils::GetExecutableDirectory() / PathUtils::PathFromUtf8(kRootFolderName)) {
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

bool UserBlockManager::IsPollDue() const {
    if (!m_scanner.HasScannedOnce()) {
        return true;
    }
    return (std::chrono::steady_clock::now() - m_lastPollTime) >= kAutoScanInterval;
}

UserBlockScanResult UserBlockManager::PollAndSync(
    BlockRegistry& registry,
    ModelCache& modelCache,
    bool force,
    bool reloadUnchanged) {

    UserBlockScanResult result;
    result.voxelBlockCount = m_scanner.GetVoxelBlockCount();
    result.modelBlockCount = m_scanner.GetModelBlockCount();

    const auto now = std::chrono::steady_clock::now();
    if (!force && m_scanner.HasScannedOnce() && (now - m_lastPollTime) < kAutoScanInterval) {
        return result;
    }
    m_lastPollTime = now;

    if (!EnsureRootDirectory()) {
        return result;
    }

    const UserBlockScanDelta delta = m_scanner.Scan(m_rootDir, reloadUnchanged);
    for (const auto& invalidatedPath : delta.invalidatedModelPaths) {
        modelCache.Invalidate(invalidatedPath);
    }

    if (delta.changed || reloadUnchanged) {
        registry.SyncUserBlocks(m_scanner.CollectSortedDefinitions());
    }

    result.changed = delta.changed;
    result.voxelBlockCount = delta.voxelBlockCount;
    result.modelBlockCount = delta.modelBlockCount;
    result.skippedCount = delta.skippedCount;
    return result;
}

bool UserBlockManager::ResolveVoxelBlockPath(
    const std::string& category,
    const std::string& blockName,
    std::filesystem::path& outPath,
    std::string* outError) const {

    const std::string normalizedName = BlockNameValidator::NormalizeBlockName(blockName);
    if (!BlockNameValidator::IsValidBlockName(normalizedName, outError)) {
        return false;
    }
    if (!BlockNameValidator::IsValidSubfolderPath(category, outError)) {
        return false;
    }

    std::filesystem::path target = m_rootDir;
    const std::string normalizedCategory = BlockNameValidator::NormalizeSubfolderInput(category);
    if (!normalizedCategory.empty()) {
        target /= PathUtils::PathFromUtf8(normalizedCategory);
    }
    target /= PathUtils::PathFromUtf8(normalizedName + VoxelBlockAssetIO::kExtension);
    outPath = std::move(target);
    return true;
}

std::string UserBlockManager::BuildPreviewRelativeSavePath(
    const std::string& category,
    const std::string& blockName) const {

    const std::string normalizedCategory = BlockNameValidator::NormalizeSubfolderInput(category);
    const std::string normalizedName = BlockNameValidator::NormalizeBlockName(blockName);
    std::string rel = std::string(kRootFolderName) + "/";
    if (!normalizedCategory.empty()) {
        rel += normalizedCategory + "/";
    }
    rel += normalizedName + VoxelBlockAssetIO::kExtension;
    return rel;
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

    std::error_code canonEc;
    const std::filesystem::path canonicalPath = std::filesystem::canonical(targetPath, canonEc);
    const std::filesystem::path& effectivePath = canonEc ? targetPath : canonicalPath;

    const std::string savedPathUtf8 = PathUtils::PathToUtf8(effectivePath);
    modelCache.Invalidate(savedPathUtf8);

    std::string blockId;
    if (!m_scanner.HasScannedOnce()) {
        PollAndSync(registry, modelCache, true);
        std::error_code relEc;
        const std::filesystem::path relPath = std::filesystem::relative(effectivePath, m_rootDir, relEc);
        if (!relEc) {
            blockId = UserBlockScanner::MakeVoxelBlockId(PathUtils::NormalizeRelativeSlashPath(relPath));
        }
    }
    else {
        std::string replacedPathUtf8;
        if (m_scanner.UpsertVoxelBlockFile(m_rootDir, effectivePath, asset, &blockId, &replacedPathUtf8)) {
            if (!replacedPathUtf8.empty() && replacedPathUtf8 != savedPathUtf8) {
                modelCache.Invalidate(replacedPathUtf8);
            }
            registry.SyncUserBlocks(m_scanner.CollectSortedDefinitions());
        }
        else {
            PollAndSync(registry, modelCache, true);
        }
    }

    if (outBlockId) {
        *outBlockId = std::move(blockId);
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
        outCategory = UserBlockScanner::ExtractCategoryFromRelativeSlash(
            PathUtils::NormalizeRelativeSlashPath(relPath));
    }
    else {
        outCategory.clear();
    }
    return true;
}

} // namespace Core3D
