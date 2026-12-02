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

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        ClearSelection();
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

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        ClearSelection();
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

std::optional<VoxelBounds> VoxelEditor3D::GetActiveFillBounds() const {
    if (!m_hasFillCornerA) {
        return std::nullopt;
    }
    if (m_hasFillCornerB) {
        return VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
    }
    if (auto cursor = GetCurrentGridCursorCoord(false)) {
        return VoxelBounds::FromCorners(m_fillCornerA, *cursor);
    }
    return VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerA);
}

bool VoxelEditor3D::ApplyFill() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "Fill failed: set corners A and B first";
        return false;
    }

    VoxelBlock tmpl = MakePlacementTemplateBlock({});
    bool truncated = false;
    auto blocks = BuildFillBlocks(*bounds, m_fillShape, tmpl, &truncated);
    if (blocks.empty()) {
        return false;
    }

    std::string label = std::string("Fill ") + FillShapeToDisplayName(m_fillShape) +
        " (" + std::to_string(blocks.size()) + ")";

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        std::move(label),
        m_voxelMap,
        blocks,
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_statusMessage = "Filled " + std::to_string(blocks.size()) + " block(s) [" +
            FillShapeToDisplayName(m_fillShape) + "]";
        if (truncated) {
            m_statusMessage += " (capped at limit)";
        }
        return true;
    }
    m_statusMessage = "Fill: no blocks changed";
    return false;
}

bool VoxelEditor3D::ClearFillRegion() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "Clear region failed: set corners A and B first";
        return false;
    }

    std::vector<VoxelCoord> toRemove;
    for (const auto& block : m_voxelMap.GetAllBlocks()) {
        if (bounds->Contains(block.coord)) {
            toRemove.push_back(block.coord);
        }
    }

    if (toRemove.empty()) {
        m_statusMessage = "Clear region: no blocks in bounds";
        return false;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Clear Region (" + std::to_string(toRemove.size()) + ")",
        m_voxelMap,
        {},
        toRemove);

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = "Cleared " + std::to_string(toRemove.size()) + " block(s) in fill region";
        return true;
    }
    return false;
}

void VoxelEditor3D::SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB) {
    m_fillCornerA = cornerA;
    m_fillCornerB = cornerB;
    m_hasFillCornerA = true;
    m_hasFillCornerB = true;
}

void VoxelEditor3D::ResetFillCorners() {
    m_hasFillCornerA = false;
    m_hasFillCornerB = false;
    m_fillCornerA = { 0, 0, 0 };
    m_fillCornerB = { 0, 0, 0 };
    m_statusMessage = "Fill corners reset";
}

void VoxelEditor3D::SetFillHasBothCorners(bool enabled) {
    m_hasFillCornerA = enabled;
    m_hasFillCornerB = enabled;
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
        m_history.Execute(std::move(cmd), m_voxelMap);
    }
    else {
        m_voxelMap.Clear();
        for (const auto& b : demoBlocks) {
            m_voxelMap.SetBlock(b);
        }
        m_history.Clear();
    }

    ClearSelection();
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

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        ClearSelection();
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
        ClearSelection();
        ResetFillCorners();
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
