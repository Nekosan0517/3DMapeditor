#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorWorkspace.h"

#include "core3d/PathUtils.h"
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

int SanitizeResolution(int resolution) {
    if (resolution <= 8) {
        return 8;
    }
    if (resolution <= 16) {
        return 16;
    }
    return 32;
}

} // namespace

void EditorWorkspace::StartNewBlock(int resolution) {
    m_blockResolution = SanitizeResolution(resolution);
    m_blockName = "新しいブロック";
    m_blockHasOrientation = true;
    m_editingSourceBlockId.clear();
    m_editingSourcePathUtf8.clear();
    m_pendingOverwriteConfirm = false;
    m_pendingOverwriteTargetUtf8.clear();

    m_blockEditor.GetMap().Clear();
    ApplyBlockEditorResolutionBounds(m_blockResolution);
    m_blockEditor.SetActiveLayerY(0);
    m_blockEditor.ResetEditorSessionState();
    m_blockEditor.ResetCameraToDefault();
    m_blockEditor.SetStatusMessage("新規ブロック作成 (" + std::to_string(m_blockResolution) + "x" +
        std::to_string(m_blockResolution) + "x" + std::to_string(m_blockResolution) + ")");
}

void EditorWorkspace::ChangeBlockResolution(int newResolution) {
    const int sanitized = SanitizeResolution(newResolution);
    if (sanitized == m_blockResolution) {
        return;
    }
    m_blockResolution = sanitized;
    ApplyBlockEditorResolutionBounds(m_blockResolution);
    const size_t trimmed = m_blockEditor.TrimBlocksToEditBounds();
    if (trimmed > 0) {
        // Clear history when out-of-bounds voxels were truncated to avoid restoring invalid coordinates.
        m_blockEditor.ResetEditorSessionState();
    }
    m_blockEditor.ResetCameraToDefault();

    std::string msg = "解像度を " + std::to_string(m_blockResolution) + "x" +
        std::to_string(m_blockResolution) + "x" + std::to_string(m_blockResolution) + " に変更";
    if (trimmed > 0) {
        msg += "（範囲外 " + std::to_string(trimmed) + " 個を削除）";
    }
    m_blockEditor.SetStatusMessage(msg);
}

bool EditorWorkspace::OpenUserBlockInEditor(const std::string& blockId) {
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

    m_blockResolution = SanitizeResolution(asset.resolution);
    m_blockName = asset.name;
    m_blockCategory = category;
    m_blockHasOrientation = asset.hasOrientation;
    m_editingSourceBlockId = def->id;
    m_editingSourcePathUtf8 = def->sourceFilePath;
    m_pendingOverwriteConfirm = false;
    m_pendingOverwriteTargetUtf8.clear();

    auto& map = m_blockEditor.GetMap();
    map.Clear();
    for (const auto& cell : asset.voxels) {
        if (cell.coord.x < 0 || cell.coord.x >= m_blockResolution ||
            cell.coord.y < 0 || cell.coord.y >= m_blockResolution ||
            cell.coord.z < 0 || cell.coord.z >= m_blockResolution) {
            continue;
        }
        VoxelBlock b;
        b.coord = cell.coord;
        b.blockId = "voxel_paint";
        b.useCustomColor = true;
        b.customColor = cell.color;
        map.SetBlock(b);
    }

    ApplyBlockEditorResolutionBounds(m_blockResolution);
    m_blockEditor.SetActiveLayerY(0);
    m_blockEditor.ResetEditorSessionState();
    m_blockEditor.ResetCameraToDefault();
    m_blockEditor.SetStatusMessage("ブロック読込完了: " + m_blockName +
        " (" + std::to_string(map.GetBlockCount()) + " ボクセル)");

    SwitchTab(WorkspaceTab::BlockEditor);
    return true;
}

bool EditorWorkspace::RequestSaveCurrentBlock() {
    if (m_blockEditor.GetMap().GetBlockCount() == 0) {
        m_blockEditor.SetStatusMessage("登録失敗: ボクセルを1個以上配置してください");
        return false;
    }

    const std::string normalizedName = PathUtils::NormalizeBlockName(m_blockName);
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

    return ExecuteSaveCurrentBlock();
}

bool EditorWorkspace::ConfirmOverwriteSave() {
    m_pendingOverwriteConfirm = false;
    m_pendingOverwriteTargetUtf8.clear();
    m_blockEditor.OnActivated();
    return ExecuteSaveCurrentBlock();
}

void EditorWorkspace::CancelOverwriteSave() {
    m_pendingOverwriteConfirm = false;
    m_pendingOverwriteTargetUtf8.clear();
    m_blockEditor.OnActivated();
    m_blockEditor.SetStatusMessage("上書き保存をキャンセルしました");
}

std::string EditorWorkspace::BuildPreviewRelativeSavePath() const {
    const std::string normalizedCategory = PathUtils::NormalizeSubfolderInput(m_blockCategory);
    const std::string normalizedName = PathUtils::NormalizeBlockName(m_blockName);
    std::string rel = "user_blocks/";
    if (!normalizedCategory.empty()) {
        rel += normalizedCategory + "/";
    }
    rel += normalizedName + VoxelBlockAssetIO::kExtension;
    return rel;
}

bool EditorWorkspace::ExecuteSaveCurrentBlock() {
    const VoxelBlockAsset asset = BuildAssetFromBlockEditor();
    std::string savedBlockId;
    std::string savedPathUtf8;
    std::string err;

    if (!m_userBlocks.SaveVoxelBlock(
            m_blockCategory,
            asset,
            m_registry,
            m_modelCache,
            &savedBlockId,
            &savedPathUtf8,
            &err)) {
        m_blockEditor.SetStatusMessage("登録失敗: " + err);
        return false;
    }

    m_blockCategory = PathUtils::NormalizeSubfolderInput(m_blockCategory);
    m_editingSourceBlockId = savedBlockId;
    m_editingSourcePathUtf8 = savedPathUtf8;

    // Auto-select the newly registered/updated block in the map editor palette.
    m_mapEditor.SyncSelectedBlockById(savedBlockId);
    m_blockEditor.SetStatusMessage("登録完了: " + m_blockName +
        " (" + std::to_string(asset.voxels.size()) + " ボクセル)");
    m_mapEditor.SetStatusMessage("ブロック登録: " + m_blockName);
    return true;
}

VoxelBlockAsset EditorWorkspace::BuildAssetFromBlockEditor() const {
    VoxelBlockAsset asset;
    asset.name = PathUtils::NormalizeBlockName(m_blockName);
    asset.resolution = m_blockResolution;
    asset.hasOrientation = m_blockHasOrientation;

    const auto& blockMap = m_blockEditor.GetMap().GetBlockMap();
    asset.voxels.reserve(blockMap.size());
    for (const auto& [coord, b] : blockMap) {
        if (coord.x < 0 || coord.x >= m_blockResolution ||
            coord.y < 0 || coord.y >= m_blockResolution ||
            coord.z < 0 || coord.z >= m_blockResolution) {
            continue;
        }
        VoxelBlockCell cell;
        cell.coord = coord;
        cell.color = b.useCustomColor ? b.customColor : ColorRGB{ 200, 200, 200 };
        asset.voxels.push_back(cell);
    }

    std::sort(asset.voxels.begin(), asset.voxels.end(), [](const VoxelBlockCell& a, const VoxelBlockCell& b) {
        if (a.coord.y != b.coord.y) return a.coord.y < b.coord.y;
        if (a.coord.z != b.coord.z) return a.coord.z < b.coord.z;
        return a.coord.x < b.coord.x;
    });
    return asset;
}

void EditorWorkspace::ApplyBlockEditorResolutionBounds(int resolution) {
    const VoxelBounds bounds{ { 0, 0, 0 }, { resolution - 1, resolution - 1, resolution - 1 } };
    m_blockEditor.SetEditBounds(bounds);
}

} // namespace Core3D
