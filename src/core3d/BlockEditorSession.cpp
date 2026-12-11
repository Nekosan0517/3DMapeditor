#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/BlockEditorSession.h"

#include "core3d/BlockNameValidator.h"
#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/PathUtils.h"
#include "core3d/UserBlockManager.h"
#include "core3d/VoxelBounds.h"
#include "core3d/VoxelEditor3D.h"
#include <algorithm>
#include <filesystem>

namespace Core3D {

namespace {

bool AreSameExistingFile(const std::filesystem::path& a, const std::filesystem::path& b) {
    if (a.empty() || b.empty()) {
        return false;
    }
    std::error_code ec;
    return std::filesystem::equivalent(a, b, ec);
}

VoxelBounds MakeEditBounds(int resolution, BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    return VoxelBounds{
        { 0, 0, 0 },
        {
            resolution * static_cast<int>(fp.x) - 1,
            resolution * static_cast<int>(fp.y) - 1,
            resolution * static_cast<int>(fp.z) - 1
        }
    };
}

} // namespace

BlockEditorSession::BlockEditorSession(
    VoxelEditor3D& blockEditor,
    VoxelEditor3D& mapEditor,
    BlockRegistry& registry,
    ModelCache& modelCache,
    UserBlockManager& userBlocks)
    : m_blockEditor(blockEditor),
      m_mapEditor(mapEditor),
      m_registry(registry),
      m_modelCache(modelCache),
      m_userBlocks(userBlocks) {
}

int BlockEditorSession::SanitizeResolution(int resolution) {
    return std::clamp(resolution, VoxelBlockAssetIO::kMinResolution, VoxelBlockAssetIO::kMaxResolution);
}

std::string BlockEditorSession::FormatResolutionLabel(int resolution) {
    if (resolution == 8) return "8x8x8";
    if (resolution == 16) return "16x16x16";
    if (resolution == 32) return "32x32x32";
    const std::string s = std::to_string(resolution);
    return s + "x" + s + "x" + s;
}

void BlockEditorSession::ClearPendingOverwrite() {
    m_pendingOverwriteConfirm = false;
    m_pendingOverwriteTargetUtf8.clear();
}

void BlockEditorSession::StartNewBlock(int resolution, BlockFootprint footprint) {
    m_resolution = SanitizeResolution(resolution);
    m_footprint = footprint.Sanitized();
    m_blockName = "新しいブロック";
    m_hasOrientation = true;
    m_lightSpec = {};
    m_editingSourceBlockId.clear();
    m_editingSourcePathUtf8.clear();
    ClearPendingOverwrite();

    m_blockEditor.GetMap().Clear();
    ApplyEditBounds();
    m_blockEditor.SetActiveLayerY(0);
    m_blockEditor.ResetEditorSessionState();
    m_blockEditor.ResetCameraToDefault();
    m_blockEditor.SetStatusMessage("新規ブロック作成 (" + FormatFootprint(m_footprint) +
        " / " + FormatResolutionLabel(m_resolution) + ")");
}

void BlockEditorSession::ChangeResolution(int newResolution) {
    const int sanitized = SanitizeResolution(newResolution);
    if (sanitized == m_resolution) {
        return;
    }
    m_resolution = sanitized;
    ApplyEditBounds();
    const size_t trimmed = m_blockEditor.TrimBlocksToEditBounds();
    if (trimmed > 0) {
        // Clear history when out-of-bounds voxels were truncated to avoid restoring invalid coordinates.
        m_blockEditor.ResetEditorSessionState();
    }
    m_blockEditor.ResetCameraToDefault();

    std::string msg = "解像度を " + FormatResolutionLabel(m_resolution) + " に変更";
    if (trimmed > 0) {
        msg += "（範囲外 " + std::to_string(trimmed) + " 個を削除）";
    }
    m_blockEditor.SetStatusMessage(msg);
}

void BlockEditorSession::ChangeFootprint(BlockFootprint newFootprint) {
    const BlockFootprint sanitized = newFootprint.Sanitized();
    if (sanitized == m_footprint) {
        return;
    }
    m_footprint = sanitized;
    ApplyEditBounds();
    const size_t trimmed = m_blockEditor.TrimBlocksToEditBounds();
    if (trimmed > 0) {
        m_blockEditor.ResetEditorSessionState();
    }
    m_blockEditor.ResetCameraToDefault();

    std::string msg = "ブロックサイズを " + FormatFootprint(m_footprint) + " に変更";
    if (trimmed > 0) {
        msg += "（範囲外 " + std::to_string(trimmed) + " 個を削除）";
    }
    m_blockEditor.SetStatusMessage(msg);
}

bool BlockEditorSession::OpenUserBlock(const std::string& blockId) {
    const BlockDefinition* def = m_registry.Find(blockId);
    if (!def || def->sourceKind != BlockSourceKind::UserVoxel || def->sourceFilePath.empty()) {
        m_mapEditor.SetStatusMessage("編集対象のユーザーブロックが見つかりません");
        return false;
    }

    VoxelBlockAsset asset;
    std::string category;
    std::string err;
    if (!m_userBlocks.LoadVoxelBlockFromFile(def->sourceFilePath, asset, category, &err)) {
        m_mapEditor.SetStatusMessage("ブロック読込失敗: " + err);
        return false;
    }

    m_resolution = SanitizeResolution(asset.resolution);
    m_footprint = asset.footprint.Sanitized();
    m_blockName = asset.name;
    m_blockCategory = category;
    m_hasOrientation = asset.hasOrientation;
    m_lightSpec = asset.light;
    m_editingSourceBlockId = def->id;
    m_editingSourcePathUtf8 = def->sourceFilePath;
    ClearPendingOverwrite();

    const VoxelBounds bounds = MakeEditBounds(m_resolution, m_footprint);
    auto& map = m_blockEditor.GetMap();
    map.Clear();
    for (const auto& cell : asset.voxels) {
        if (!bounds.Contains(cell.coord)) {
            continue;
        }
        VoxelBlock b;
        b.coord = cell.coord;
        b.blockId = kPaintVoxelBlockId;
        b.useCustomColor = true;
        b.isEmissive = cell.emissive;
        b.customColor = cell.color;
        map.SetBlock(b);
    }

    ApplyEditBounds();
    m_blockEditor.SetActiveLayerY(0);
    m_blockEditor.ResetEditorSessionState();
    m_blockEditor.ResetCameraToDefault();
    m_blockEditor.SetStatusMessage("ブロック読込完了: " + m_blockName +
        " (" + std::to_string(map.GetBlockCount()) + " ボクセル)");
    return true;
}

bool BlockEditorSession::RequestSave() {
    if (m_blockEditor.GetMap().GetBlockCount() == 0) {
        m_blockEditor.SetStatusMessage("登録失敗: ボクセルを1個以上配置してください");
        return false;
    }

    const std::string normalizedName = BlockNameValidator::NormalizeBlockName(m_blockName);
    std::filesystem::path targetPath;
    std::string err;
    if (!m_userBlocks.ResolveVoxelBlockPath(m_blockCategory, normalizedName, targetPath, &err)) {
        m_blockEditor.SetStatusMessage("登録失敗: " + err);
        return false;
    }

    m_blockName = normalizedName;

    std::error_code ec;
    const bool exists = std::filesystem::exists(targetPath, ec);
    const std::filesystem::path editingPath = PathUtils::PathFromUtf8(m_editingSourcePathUtf8);
    if (exists && !AreSameExistingFile(targetPath, editingPath)) {
        m_pendingOverwriteConfirm = true;
        m_pendingOverwriteTargetUtf8 = BuildPreviewRelativeSavePath();
        return false;
    }

    return ExecuteSave();
}

bool BlockEditorSession::ConfirmOverwriteSave() {
    ClearPendingOverwrite();
    m_blockEditor.OnActivated();
    return ExecuteSave();
}

void BlockEditorSession::CancelOverwriteSave() {
    ClearPendingOverwrite();
    m_blockEditor.OnActivated();
    m_blockEditor.SetStatusMessage("上書き保存をキャンセルしました");
}

const std::string& BlockEditorSession::BuildPreviewRelativeSavePath() const {
    if (!m_previewPathValid ||
        m_cachedPreviewCategory != m_blockCategory ||
        m_cachedPreviewName != m_blockName) {
        m_cachedPreviewCategory = m_blockCategory;
        m_cachedPreviewName = m_blockName;
        m_cachedPreviewPath = m_userBlocks.BuildPreviewRelativeSavePath(m_blockCategory, m_blockName);
        m_previewPathValid = true;
    }
    return m_cachedPreviewPath;
}

bool BlockEditorSession::ExecuteSave() {
    const VoxelBlockAsset asset = BuildAssetFromEditor();
    std::string savedBlockId;
    std::string savedPathUtf8;
    std::string err;

    if (!m_userBlocks.SaveVoxelBlock(
            m_blockCategory, asset, m_registry, m_modelCache,
            &savedBlockId, &savedPathUtf8, &err)) {
        m_blockEditor.SetStatusMessage("登録失敗: " + err);
        return false;
    }

    m_blockCategory = BlockNameValidator::NormalizeSubfolderInput(m_blockCategory);
    m_editingSourceBlockId = savedBlockId;
    m_editingSourcePathUtf8 = savedPathUtf8;

    // Auto-select the newly registered/updated block in the map editor palette.
    m_mapEditor.SyncSelectedBlockById(savedBlockId);
    m_blockEditor.SetStatusMessage("登録完了: " + m_blockName +
        " (" + std::to_string(asset.voxels.size()) + " ボクセル)");
    m_mapEditor.SetStatusMessage("ブロック登録: " + m_blockName);
    return true;
}

VoxelBlockAsset BlockEditorSession::BuildAssetFromEditor() const {
    VoxelBlockAsset asset;
    asset.name = BlockNameValidator::NormalizeBlockName(m_blockName);
    asset.resolution = m_resolution;
    asset.footprint = m_footprint.Sanitized();
    asset.hasOrientation = m_hasOrientation;
    asset.light = SanitizeBlockLightSpec(m_lightSpec);

    const VoxelBounds bounds = MakeEditBounds(m_resolution, m_footprint);
    const auto& blockMap = m_blockEditor.GetMap().GetBlockMap();
    asset.voxels.reserve(blockMap.size());
    for (const auto& [coord, b] : blockMap) {
        if (!bounds.Contains(coord)) {
            continue;
        }
        VoxelBlockCell cell;
        cell.coord = coord;
        cell.color = b.useCustomColor ? b.customColor : kDefaultPaintColor;
        cell.emissive = b.isEmissive;
        asset.voxels.push_back(cell);
    }

    std::sort(asset.voxels.begin(), asset.voxels.end(), [](const VoxelBlockCell& a, const VoxelBlockCell& b) {
        return a.coord < b.coord;
    });
    return asset;
}

void BlockEditorSession::ApplyEditBounds() {
    m_blockEditor.SetEditBounds(MakeEditBounds(m_resolution, m_footprint));
    m_blockEditor.GetGridOptions().blockSubdivisionStep = m_footprint.IsUnit() ? 0 : m_resolution;
}

} // namespace Core3D
