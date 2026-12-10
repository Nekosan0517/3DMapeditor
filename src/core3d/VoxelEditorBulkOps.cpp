#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/MapJsonSerializer.h"
#include "core3d/PathUtils.h"
#include <string>
#include <vector>

namespace Core3D {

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
        const auto existingCoords = m_voxelMap.GetAllCoords();
        if (!CommitMapMutations("デモ配置", demoBlocks, existingCoords, ClearSelectionInSnapshot)) {
            ClearSelection(true);
        }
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
    if (m_voxelMap.GetBlockCount() == 0) {
        m_statusMessage = "マップは既に空です";
        return;
    }

    const auto allCoords = m_voxelMap.GetAllCoords();
    if (CommitMapMutations("全消去", {}, allCoords, ClearSelectionInSnapshot)) {
        m_statusMessage = "マップを全消去しました";
    }
}

bool VoxelEditor3D::SaveToJson(const std::string& path) {
    const bool ok = MapJsonSerializer::SaveVoxelMap(path, m_voxelMap);
    m_statusMessage = ok ? ("保存完了: " + path) : "JSON保存に失敗しました";
    return ok;
}

bool VoxelEditor3D::LoadFromJson(const std::string& path) {
    const bool ok = MapJsonSerializer::LoadVoxelMap(path, m_voxelMap);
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
    SyncSelectedBlockById(blockId);
    m_statusMessage = "モデル登録完了 (" + std::to_string(loaded->totalTriangles) + " 三角形): " + stem;
    return true;
}

} // namespace Core3D
