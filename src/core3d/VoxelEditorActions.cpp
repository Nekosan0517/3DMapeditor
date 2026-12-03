#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include <algorithm>
#include <string>
#include <vector>

namespace Core3D {

VoxelBlock VoxelEditor3D::MakePlacementTemplateBlock(const VoxelCoord& coord) const {
    VoxelBlock block;
    block.coord = coord;

    const auto& defs = m_registry.GetAll();
    if (!defs.empty()) {
        size_t idx = std::min(m_selectedBlockIndex, defs.size() - 1);
        const BlockDefinition& def = defs[idx];
        block.blockId = def.id;
        block.modelPath = def.defaultModelPath;
        block.hasOrientation = def.hasOrientation;
        if (def.hasOrientation) {
            block.facing = m_placementFacing;
            block.quarterTurn = m_placementTurn;
        }
    }
    return block;
}

void VoxelEditor3D::PlaceBlockAt(const VoxelCoord& coord) {
    const auto& defs = m_registry.GetAll();
    if (defs.empty()) {
        return;
    }

    VoxelBlock block = MakePlacementTemplateBlock(coord);
    size_t idx = std::min(m_selectedBlockIndex, defs.size() - 1);
    const std::string displayName = defs[idx].displayName;

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Place " + displayName,
        m_voxelMap,
        { block },
        {});
    if (!cmd) {
        return;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    if (m_autoFollowPlacedBlock) {
        VoxelSelection nextSel;
        nextSel.SelectSingle(coord);
        afterState.selection = nextSel.CaptureSnapshot();
        afterState.isSelectingBoxSecondCorner = false;
    }

    const std::string label = cmd->GetLabel();
    if (ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState)) {
        if (m_autoFollowPlacedBlock) {
            FocusCameraOnSelection();
        }
        m_statusMessage = "Placed " + displayName + " at (" +
            std::to_string(coord.x) + ", " +
            std::to_string(coord.y) + ", " +
            std::to_string(coord.z) + ")";
    }
}

bool VoxelEditor3D::RemoveBlockAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return false;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Delete Block",
        m_voxelMap,
        {},
        { coord });
    if (!cmd) {
        return false;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    VoxelSelection nextSel;
    nextSel.RestoreSnapshot(beforeState.selection);
    nextSel.RemoveBlock(coord);
    if (!nextSel.HasSelectedBlocks()) {
        nextSel.ClearBox();
    }
    afterState.selection = nextSel.CaptureSnapshot();

    const std::string label = cmd->GetLabel();
    return ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState);
}

bool VoxelEditor3D::DeleteSelectedBlocks() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    std::vector<VoxelCoord> coords;
    coords.reserve(blocks.size());
    for (const auto& b : blocks) {
        coords.push_back(b.coord);
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Delete " + std::to_string(coords.size()) + " Block(s)",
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
        m_statusMessage = "Deleted " + std::to_string(coords.size()) + " selected block(s)";
        return true;
    }
    return false;
}

bool VoxelEditor3D::RotateBlockAt(const VoxelCoord& coord, BlockOrientStep step) {
    auto existing = m_voxelMap.GetBlock(coord);
    if (!existing) {
        return false;
    }

    VoxelBlock rotated = *existing;
    const BlockFacing prevFacing = rotated.facing;
    const BlockQuarterTurn prevTurn = rotated.quarterTurn;
    StepBlockOrientation(rotated.facing, rotated.quarterTurn, step);
    if (rotated.facing == prevFacing && rotated.quarterTurn == prevTurn) {
        return false;
    }
    rotated.hasOrientation = true;

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        std::string("Rotate Block ") + OrientStepToString(step),
        m_voxelMap,
        { rotated },
        {});

    return m_history.Execute(std::move(cmd), m_voxelMap);
}

bool VoxelEditor3D::RotateSelectedBlocks(BlockOrientStep step) {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    bool anyChanged = false;
    for (auto& b : blocks) {
        const BlockFacing prevFacing = b.facing;
        const BlockQuarterTurn prevTurn = b.quarterTurn;
        StepBlockOrientation(b.facing, b.quarterTurn, step);
        if (b.facing != prevFacing || b.quarterTurn != prevTurn) {
            b.hasOrientation = true;
            anyChanged = true;
        }
    }
    if (!anyChanged) {
        return false;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        std::string("Rotate Selected ") + OrientStepToString(step),
        m_voxelMap,
        blocks,
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_statusMessage = "Rotated " + std::to_string(blocks.size()) + " selected block(s)";
        return true;
    }
    return false;
}

bool VoxelEditor3D::MoveSelectedBlocks(const VoxelCoord& delta) {
    if (delta.x == 0 && delta.y == 0 && delta.z == 0) {
        return false;
    }

    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    std::vector<VoxelCoord> oldCoords;
    oldCoords.reserve(blocks.size());
    std::vector<VoxelBlock> movedBlocks;
    movedBlocks.reserve(blocks.size());

    for (const auto& b : blocks) {
        oldCoords.push_back(b.coord);
        VoxelBlock moved = b;
        moved.coord.x += delta.x;
        moved.coord.y += delta.y;
        moved.coord.z += delta.z;
        movedBlocks.push_back(std::move(moved));
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "Move " + std::to_string(movedBlocks.size()) + " Block(s)",
        m_voxelMap,
        movedBlocks,
        oldCoords);
    if (!cmd) {
        return false;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    VoxelSelection nextSel;
    for (const auto& b : movedBlocks) {
        nextSel.AddBlock(b.coord);
    }
    if (auto oldBox = m_selection.GetBoxBounds()) {
        nextSel.SetBox(
            { oldBox->min.x + delta.x, oldBox->min.y + delta.y, oldBox->min.z + delta.z },
            { oldBox->max.x + delta.x, oldBox->max.y + delta.y, oldBox->max.z + delta.z });
    }
    afterState.selection = nextSel.CaptureSnapshot();
    afterState.isSelectingBoxSecondCorner = false;

    const std::string label = cmd->GetLabel();
    if (ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState)) {
        FocusCameraOnSelection();
        m_statusMessage = "Moved " + std::to_string(movedBlocks.size()) + " block(s) by (" +
            std::to_string(delta.x) + ", " +
            std::to_string(delta.y) + ", " +
            std::to_string(delta.z) + ")";
        return true;
    }
    return false;
}

void VoxelEditor3D::FocusCameraOnSelection() {
    m_selection.PruneMissingBlocks(m_voxelMap);
    const auto coords = m_selection.GetSelectedCoords();
    if (coords.empty()) {
        return;
    }

    VoxelCoord minC = coords.front();
    VoxelCoord maxC = coords.front();
    for (const auto& c : coords) {
        minC.x = std::min(minC.x, c.x);
        minC.y = std::min(minC.y, c.y);
        minC.z = std::min(minC.z, c.z);
        maxC.x = std::max(maxC.x, c.x);
        maxC.y = std::max(maxC.y, c.y);
        maxC.z = std::max(maxC.z, c.z);
    }

    const float s = m_voxelMap.GetVoxelSize();
    VECTOR pivot = VGet(
        static_cast<float>(minC.x + maxC.x) * 0.5f * s,
        static_cast<float>(minC.y + maxC.y) * 0.5f * s,
        static_cast<float>(minC.z + maxC.z) * 0.5f * s);
    m_camera.FocusOn(pivot);
}

void VoxelEditor3D::SelectBlockAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return;
    }
    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    VoxelSelection nextSel;
    nextSel.SelectSingle(coord);
    afterState.selection = nextSel.CaptureSnapshot();
    afterState.isSelectingBoxSecondCorner = false;

    if (!ExecuteWithStateHistory("Select Block", nullptr, beforeState, afterState)) {
        m_selection.SelectSingle(coord);
        m_isSelectingBoxSecondCorner = false;
    }
    FocusCameraOnSelection();
}

void VoxelEditor3D::ToggleBlockSelectionAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return;
    }
    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    VoxelSelection nextSel;
    nextSel.RestoreSnapshot(beforeState.selection);
    nextSel.ClearBox();
    afterState.isSelectingBoxSecondCorner = false;
    nextSel.ToggleBlock(coord);
    afterState.selection = nextSel.CaptureSnapshot();

    ExecuteWithStateHistory("Toggle Selection", nullptr, beforeState, afterState);
    FocusCameraOnSelection();
    m_statusMessage = "Selected blocks: " + std::to_string(m_selection.GetSelectedBlockCount());
}

void VoxelEditor3D::ClearSelection(bool recordHistory) {
    CancelTransientToolStates();
    if (recordHistory) {
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.selection = {};
        afterState.isSelectingBoxSecondCorner = false;
        if (ExecuteWithStateHistory("Clear Selection", nullptr, beforeState, afterState)) {
            return;
        }
    }
    m_selection.Clear();
    m_isSelectingBoxSecondCorner = false;
}

bool VoxelEditor3D::Undo() {
    if (!m_history.CanUndo()) {
        m_statusMessage = "Nothing to Undo";
        return false;
    }
    std::string label = m_history.GetUndoLabel();
    if (m_history.Undo(m_voxelMap)) {
        CancelTransientToolStates();
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = "Undo: " + label;
        return true;
    }
    return false;
}

bool VoxelEditor3D::Redo() {
    if (!m_history.CanRedo()) {
        m_statusMessage = "Nothing to Redo";
        return false;
    }
    std::string label = m_history.GetRedoLabel();
    if (m_history.Redo(m_voxelMap)) {
        CancelTransientToolStates();
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = "Redo: " + label;
        return true;
    }
    return false;
}

} // namespace Core3D
