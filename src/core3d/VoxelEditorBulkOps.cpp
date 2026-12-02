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
    auto dims = m_clipboard.GetDimensions();
    m_statusMessage = "Copied " + std::to_string(blocks.size()) + " block(s) [" +
        std::to_string(dims.x) + "x" + std::to_string(dims.y) + "x" + std::to_string(dims.z) + "]";
    return true;
}

bool VoxelEditor3D::CutSelection() {
    if (!CopySelection()) {
        return false;
    }

    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    std::vector<VoxelCoord> coords;
    coords.reserve(blocks.size());
    for (const auto& b : blocks) {
        coords.push_back(b.coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Cut " + std::to_string(coords.size()) + " Block(s)",
        m_voxelMap,
        {},
        coords);
    if (!cmd) {
        return false;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    afterState.selection = {};
    afterState.isSelectingBoxSecondCorner = false;

    const std::string label = cmd->GetLabel();
    if (ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState)) {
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

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    afterState.selection = {};
    afterState.isSelectingBoxSecondCorner = false;

    const std::string label = cmd->GetLabel();
    if (ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState)) {
        m_statusMessage = "Pasted " + std::to_string(placed.size()) + " block(s) at (" +
            std::to_string(anchorCoord.x) + ", " +
            std::to_string(anchorCoord.y) + ", " +
            std::to_string(anchorCoord.z) + ")";
        return true;
    }
    return false;
}

void VoxelEditor3D::RotateClipboard(bool clockwise) {
    if (m_clipboard.IsEmpty()) {
        return;
    }
    m_clipboard.RotateY(clockwise);
    auto dims = m_clipboard.GetDimensions();
    m_statusMessage = std::string(clockwise ? "Rotated clipboard +90 deg [" : "Rotated clipboard -90 deg [") +
        std::to_string(dims.x) + "x" + std::to_string(dims.y) + "x" + std::to_string(dims.z) + "]";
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
        std::vector<VoxelCoord> existingCoords;
        for (const auto& b : m_voxelMap.GetAllBlocks()) {
            existingCoords.push_back(b.coord);
        }
        auto cmd = VoxelBatchCommand::CreateFromMutations(
            "Populate Demo Scene",
            m_voxelMap,
            demoBlocks,
            existingCoords);
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.selection = {};
        afterState.isSelectingBoxSecondCorner = false;
        ExecuteWithStateHistory("Populate Demo Scene", std::move(cmd), beforeState, afterState);
    }
    else {
        m_voxelMap.Clear();
        for (const auto& b : demoBlocks) {
            m_voxelMap.SetBlock(b);
        }
        m_history.Clear();
        ClearSelection(false);
        ResetFillCorners(false);
        CancelTransientToolStates();
    }

    m_statusMessage = "Populated demo voxel scene";
}

void VoxelEditor3D::ClearMap() {
    auto all = m_voxelMap.GetAllBlocks();
    if (all.empty()) {
        m_statusMessage = "Map is already empty";
        return;
    }

    std::vector<VoxelCoord> coords;
    coords.reserve(all.size());
    for (const auto& b : all) {
        coords.push_back(b.coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Clear Map",
        m_voxelMap,
        {},
        coords);
    if (!cmd) {
        return;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    afterState.selection = {};
    afterState.isSelectingBoxSecondCorner = false;

    if (ExecuteWithStateHistory("Clear Map", std::move(cmd), beforeState, afterState)) {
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
        m_history.Clear();
        ClearSelection(false);
        ResetFillCorners(false);
        CancelTransientToolStates();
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
