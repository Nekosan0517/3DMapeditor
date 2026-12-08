#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/MapJsonSerializer.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace Core3D {

bool VoxelEditor3D::CopySelection() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        m_statusMessage = "コピー失敗: ブロックが選択されていません";
        return false;
    }

    m_clipboard.CopyFrom(blocks);
    m_statusMessage = std::to_string(blocks.size()) + " 個をコピー [" +
        FormatDimensions(m_clipboard.GetDimensions()) + "]";
    return true;
}

bool VoxelEditor3D::CutSelection() {
    if (!CopySelection()) {
        return false;
    }

    const auto coords = ExtractCoords(m_selection.CollectSelectedBlocks(m_voxelMap));
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "切取 (" + std::to_string(coords.size()) + "個)",
        m_voxelMap,
        {},
        coords);
    if (!cmd) {
        return false;
    }

    const std::string label = cmd->GetLabel();
    if (CommitStateChange(label, std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = std::to_string(coords.size()) + " 個を切り取りました";
        return true;
    }
    return false;
}

bool VoxelEditor3D::EnterPasteMode() {
    if (m_clipboard.IsEmpty()) {
        m_statusMessage = "貼付失敗: クリップボードが空です";
        return false;
    }
    SetToolMode(VoxelToolMode::Paste);
    m_statusMessage = "貼付モード (" + std::to_string(m_clipboard.GetBlockCount()) +
        "個) - 左クリックで配置 / A・Dで回転";
    return true;
}

bool VoxelEditor3D::PasteAt(const VoxelCoord& anchorCoord) {
    if (m_clipboard.IsEmpty()) {
        return false;
    }

    auto placed = m_clipboard.InstantiateAt(anchorCoord);
    FilterBlocksToEditBounds(placed);
    if (placed.empty()) {
        m_statusMessage = "貼付失敗: 編集範囲内に収まるブロックがありません";
        return false;
    }
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "貼付 (" + std::to_string(placed.size()) + "個)",
        m_voxelMap,
        placed,
        {});
    if (!cmd) {
        return false;
    }

    const std::string label = cmd->GetLabel();
    if (CommitStateChange(label, std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = std::to_string(placed.size()) + " 個を " + FormatCoord(anchorCoord) + " に貼付";
        return true;
    }
    return false;
}

void VoxelEditor3D::RotateClipboard(bool clockwise) {
    if (m_clipboard.IsEmpty()) {
        return;
    }
    m_clipboard.RotateY(clockwise);
    m_statusMessage = std::string(clockwise ? "クリップボードを +90° 回転 [" : "クリップボードを -90° 回転 [") +
        FormatDimensions(m_clipboard.GetDimensions()) + "]";
}

void VoxelEditor3D::PopulateDemoBlocks(bool recordHistory) {
    std::vector<VoxelBlock> demoBlocks;
    demoBlocks.reserve(28);

    // 5x5 floor of stone & grass
    for (int x = -2; x <= 2; ++x) {
        for (int z = -2; z <= 2; ++z) {
            VoxelBlock floor;
            floor.coord = { x, 0, z };
            floor.blockId = ((x + z) % 2 == 0) ? "stone" : "grass";
            demoBlocks.push_back(std::move(floor));
        }
    }

    // Oriented functional blocks on top (y = 1)
    VoxelBlock stairs;
    stairs.coord = { 0, 1, 0 };
    stairs.blockId = "stairs";
    stairs.hasOrientation = true;
    stairs.facing = BlockFacing::East;
    demoBlocks.push_back(std::move(stairs));

    VoxelBlock sw;
    sw.coord = { -1, 1, 1 };
    sw.blockId = "switch";
    sw.hasOrientation = true;
    sw.facing = BlockFacing::South;
    demoBlocks.push_back(std::move(sw));

    VoxelBlock spawner;
    spawner.coord = { 1, 1, -1 };
    spawner.blockId = "spawner";
    spawner.hasOrientation = true;
    spawner.facing = BlockFacing::Up;
    spawner.quarterTurn = BlockQuarterTurn::Deg90;
    demoBlocks.push_back(std::move(spawner));

    if (recordHistory) {
        const auto existingCoords = ExtractCoords(m_voxelMap.GetAllBlocks());
        auto cmd = VoxelBatchCommand::CreateFromMutations(
            "デモ配置",
            m_voxelMap,
            demoBlocks,
            existingCoords);
        CommitStateChange("デモ配置", std::move(cmd), ClearSelectionInSnapshot);
    }
    else {
        m_voxelMap.Clear();
        for (const auto& b : demoBlocks) {
            m_voxelMap.SetBlock(b);
        }
        ResetEditorSessionState();
    }

    m_statusMessage = "デモシーンを配置しました";
}

void VoxelEditor3D::ClearMap() {
    const auto& blockMap = m_voxelMap.GetBlockMap();
    if (blockMap.empty()) {
        m_statusMessage = "マップは既に空です";
        return;
    }

    std::vector<VoxelCoord> allCoords;
    allCoords.reserve(blockMap.size());
    for (const auto& [coord, block] : blockMap) {
        allCoords.push_back(coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "全消去",
        m_voxelMap,
        {},
        allCoords);
    if (!cmd) {
        return;
    }

    if (CommitStateChange("全消去", std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = "マップを全消去しました";
    }
}

bool VoxelEditor3D::SaveToJson(const std::string& path) {
    bool ok = MapJsonSerializer::SaveVoxelMap(path, m_voxelMap);
    m_statusMessage = ok ? ("保存完了: " + path) : "JSON保存に失敗しました";
    return ok;
}

bool VoxelEditor3D::LoadFromJson(const std::string& path) {
    bool ok = MapJsonSerializer::LoadVoxelMap(path, m_voxelMap);
    if (ok) {
        ResetEditorSessionState();
        m_statusMessage = std::to_string(m_voxelMap.GetBlockCount()) + " 個を読み込みました";
    }
    else {
        m_statusMessage = "JSON読込に失敗しました";
    }
    return ok;
}

bool VoxelEditor3D::RegisterModelBlock(const std::string& path) {
    std::string err;
    auto loaded = m_modelCache.GetOrLoad(path, &err);
    if (!loaded) {
        m_statusMessage = "モデル読込失敗: " + err;
        return false;
    }

    const std::string stem = PathUtils::PathToUtf8(PathUtils::PathFromUtf8(path).stem());
    const std::string blockId = "model_" + stem;
    m_registry.Register({
        blockId,
        "モデル: " + stem + "（向き対応）",
        { 230, 210, 140 },
        true,
        path,
        BlockSourceKind::ExternalModel,
        "",
        path
    });
    const auto& defs = m_registry.GetAll();
    for (size_t i = 0; i < defs.size(); ++i) {
        if (defs[i].id == blockId) {
            m_selectedBlockIndex = i;
            break;
        }
    }
    m_statusMessage = "モデル登録完了 (" + std::to_string(loaded->totalTriangles) + " 三角形): " + stem;
    return true;
}

} // namespace Core3D
