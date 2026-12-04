#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/MapJsonSerializer.h"
#include <filesystem>
#include <string>
#include <vector>

namespace Core3D {

bool VoxelEditor3D::CopySelection() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        m_statusMessage = "Copy failed: no blocks selected";
        return false;
    }

    m_clipboard.CopyFrom(blocks);
    m_statusMessage = "Copied " + std::to_string(blocks.size()) + " block(s) [" +
        FormatDimensions(m_clipboard.GetDimensions()) + "]";
    return true;
}

bool VoxelEditor3D::CutSelection() {
    if (!CopySelection()) {
        return false;
    }

    const auto coords = ExtractCoords(m_selection.CollectSelectedBlocks(m_voxelMap));
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Cut " + std::to_string(coords.size()) + " Block(s)",
        m_voxelMap,
        {},
        coords);
    if (!cmd) {
        return false;
    }

    const std::string label = cmd->GetLabel();
    if (CommitStateChange(label, std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = "Cut " + std::to_string(coords.size()) + " block(s) to clipboard";
        return true;
    }
    return false;
}

bool VoxelEditor3D::EnterPasteMode() {
    if (m_clipboard.IsEmpty()) {
        m_statusMessage = "Paste failed: clipboard is empty";
        return false;
    }
    SetToolMode(VoxelToolMode::Paste);
    m_statusMessage = "Paste mode (" + std::to_string(m_clipboard.GetBlockCount()) +
        " blocks) - Left Click to place, R to rotate";
    return true;
}

bool VoxelEditor3D::PasteAt(const VoxelCoord& anchorCoord) {
    if (m_clipboard.IsEmpty()) {
        return false;
    }

    auto placed = m_clipboard.InstantiateAt(anchorCoord);
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Paste " + std::to_string(placed.size()) + " Block(s)",
        m_voxelMap,
        placed,
        {});
    if (!cmd) {
        return false;
    }

    const std::string label = cmd->GetLabel();
    if (CommitStateChange(label, std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = "Pasted " + std::to_string(placed.size()) + " block(s) at " + FormatCoord(anchorCoord);
        return true;
    }
    return false;
}

void VoxelEditor3D::RotateClipboard(bool clockwise) {
    if (m_clipboard.IsEmpty()) {
        return;
    }
    m_clipboard.RotateY(clockwise);
    m_statusMessage = std::string(clockwise ? "Rotated clipboard +90 deg [" : "Rotated clipboard -90 deg [") +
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
            "Populate Demo Scene",
            m_voxelMap,
            demoBlocks,
            existingCoords);
        CommitStateChange("Populate Demo Scene", std::move(cmd), ClearSelectionInSnapshot);
    }
    else {
        m_voxelMap.Clear();
        for (const auto& b : demoBlocks) {
            m_voxelMap.SetBlock(b);
        }
        ResetEditorSessionState();
    }

    m_statusMessage = "Populated demo voxel scene";
}

void VoxelEditor3D::ClearMap() {
    auto all = m_voxelMap.GetAllBlocks();
    if (all.empty()) {
        m_statusMessage = "Map is already empty";
        return;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Clear Map",
        m_voxelMap,
        {},
        ExtractCoords(all));
    if (!cmd) {
        return;
    }

    if (CommitStateChange("Clear Map", std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = "Cleared 3D voxel map";
    }
}

bool VoxelEditor3D::SaveToJson(const std::string& path) {
    bool ok = MapJsonSerializer::SaveVoxelMap(path, m_voxelMap);
    m_statusMessage = ok ? ("Saved: " + path) : "Failed to save Voxel JSON";
    return ok;
}

bool VoxelEditor3D::LoadFromJson(const std::string& path) {
    bool ok = MapJsonSerializer::LoadVoxelMap(path, m_voxelMap);
    if (ok) {
        ResetEditorSessionState();
        m_statusMessage = "Loaded " + std::to_string(m_voxelMap.GetBlockCount()) + " blocks";
    }
    else {
        m_statusMessage = "Failed to load Voxel JSON";
    }
    return ok;
}

bool VoxelEditor3D::RegisterModelBlock(const std::string& path) {
    std::string err;
    auto loaded = m_modelCache.GetOrLoad(path, &err);
    if (!loaded) {
        m_statusMessage = "Model load failed: " + err;
        return false;
    }

    std::string stem = std::filesystem::path(path).stem().string();
    std::string blockId = "model_" + stem;
    m_registry.Register({ blockId, "Model: " + stem + " (Oriented)", { 230, 210, 140 }, true, path });
    const auto& defs = m_registry.GetAll();
    for (size_t i = 0; i < defs.size(); ++i) {
        if (defs[i].id == blockId) {
            m_selectedBlockIndex = i;
            break;
        }
    }
    m_statusMessage = "Registered model (" + std::to_string(loaded->totalTriangles) + " tris): " + stem;
    return true;
}

} // namespace Core3D
