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

    if (m_colorPaintMode) {
        block.blockId = "voxel_paint";
        block.hasOrientation = false;
        block.useCustomColor = true;
        block.customColor = m_paintColor;
        return block;
    }

    if (const BlockDefinition* def = GetSelectedBlockDefinition()) {
        block.blockId = def->id;
        // User blocks resolve their model path dynamically from BlockRegistry so map JSON stays portable.
        if (def->sourceKind == BlockSourceKind::ExternalModel) {
            block.modelPath = def->defaultModelPath;
        }
        block.hasOrientation = def->hasOrientation;
        if (def->hasOrientation) {
            block.facing = m_placementFacing;
            block.quarterTurn = m_placementTurn;
        }
    }
    return block;
}

void VoxelEditor3D::PlaceBlockAt(const VoxelCoord& coord) {
    if (!IsCoordEditable(coord)) {
        m_statusMessage = "配置範囲外です";
        return;
    }

    std::string displayName = "ボクセル";
    if (!m_colorPaintMode) {
        const BlockDefinition* def = GetSelectedBlockDefinition();
        if (!def) {
            return;
        }
        displayName = def->displayName;
    }

    VoxelBlock block = MakePlacementTemplateBlock(coord);

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "配置: " + displayName,
        m_voxelMap,
        { block },
        {});
    if (!cmd) {
        return;
    }

    const std::string label = cmd->GetLabel();
    const bool committed = CommitStateChange(label, std::move(cmd), [&](VoxelEditorStateSnapshot& state) {
        if (m_autoFollowPlacedBlock) {
            ModifySelectionSnapshot(state.selection, [&](VoxelSelection& sel) {
                sel.SelectSingle(coord);
            });
            state.isSelectingBoxSecondCorner = false;
        }
    });
    if (committed) {
        if (m_autoFollowPlacedBlock) {
            FocusCameraOnSelection();
        }
        m_statusMessage = displayName + " を " + FormatCoord(coord) + " に配置";
    }
}

bool VoxelEditor3D::RemoveBlockAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return false;
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "ブロック削除",
        m_voxelMap,
        {},
        { coord });
    if (!cmd) {
        return false;
    }

    const std::string label = cmd->GetLabel();
    return CommitStateChange(label, std::move(cmd), [&](VoxelEditorStateSnapshot& state) {
        ModifySelectionSnapshot(state.selection, [&](VoxelSelection& sel) {
            sel.RemoveBlock(coord);
            if (!sel.HasSelectedBlocks()) {
                sel.ClearBox();
            }
        });
    });
}

bool VoxelEditor3D::DeleteSelectedBlocks() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    const auto coords = ExtractCoords(blocks);
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "削除 (" + std::to_string(coords.size()) + "個)",
        m_voxelMap,
        {},
        coords);
    if (!cmd) {
        return false;
    }

    const std::string label = cmd->GetLabel();
    if (CommitStateChange(label, std::move(cmd), ClearSelectionInSnapshot)) {
        m_statusMessage = "選択ブロック " + std::to_string(coords.size()) + " 個を削除";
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
        std::string("ブロック回転 (") + OrientStepToString(step) + ")",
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
        std::string("選択回転 (") + OrientStepToString(step) + ")",
        m_voxelMap,
        blocks,
        {});

    if (m_history.Execute(std::move(cmd), m_voxelMap)) {
        m_statusMessage = "選択ブロック " + std::to_string(blocks.size()) + " 個を回転";
        return true;
    }
    return false;
}

bool VoxelEditor3D::MoveSelectedBlocks(const VoxelCoord& delta) {
    if (delta.IsZero()) {
        return false;
    }

    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        return false;
    }

    const auto oldCoords = ExtractCoords(blocks);
    std::vector<VoxelBlock> movedBlocks;
    movedBlocks.reserve(blocks.size());
    for (const auto& b : blocks) {
        VoxelBlock moved = b;
        moved.coord += delta;
        if (!IsCoordEditable(moved.coord)) {
            m_statusMessage = "移動失敗: 編集範囲の外には移動できません";
            return false;
        }
        movedBlocks.push_back(std::move(moved));
    }

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        "移動 (" + std::to_string(movedBlocks.size()) + "個)",
        m_voxelMap,
        movedBlocks,
        oldCoords);
    if (!cmd) {
        return false;
    }

    const auto oldBox = m_selection.GetBoxBounds();
    const std::string label = cmd->GetLabel();
    const bool committed = CommitStateChange(label, std::move(cmd), [&](VoxelEditorStateSnapshot& state) {
        VoxelSelection nextSel;
        for (const auto& b : movedBlocks) {
            nextSel.AddBlock(b.coord);
        }
        if (oldBox) {
            const VoxelBounds movedBox = oldBox->Translated(delta);
            nextSel.SetBox(movedBox.min, movedBox.max);
        }
        state.selection = nextSel.CaptureSnapshot();
        state.isSelectingBoxSecondCorner = false;
    });

    if (committed) {
        FocusCameraOnSelection();
        m_statusMessage = std::to_string(movedBlocks.size()) + " 個を " + FormatCoord(delta) + " 移動";
        return true;
    }
    return false;
}

void VoxelEditor3D::FocusCameraOnSelection() {
    m_selection.PruneMissingBlocks(m_voxelMap);
    if (auto bounds = m_selection.GetSelectedBounds()) {
        m_camera.FocusOn(bounds->GetWorldCenter(m_voxelMap.GetVoxelSize()));
    }
}

void VoxelEditor3D::SelectBlockAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return;
    }
    const bool committed = CommitStateChange("ブロック選択", nullptr, [&](VoxelEditorStateSnapshot& state) {
        ModifySelectionSnapshot(state.selection, [&](VoxelSelection& sel) {
            sel.SelectSingle(coord);
        });
        state.isSelectingBoxSecondCorner = false;
    });
    if (!committed) {
        m_selection.SelectSingle(coord);
        m_isSelectingBoxSecondCorner = false;
    }
    FocusCameraOnSelection();
}

void VoxelEditor3D::ToggleBlockSelectionAt(const VoxelCoord& coord) {
    if (!m_voxelMap.HasBlock(coord)) {
        return;
    }
    CommitStateChange("選択切替", nullptr, [&](VoxelEditorStateSnapshot& state) {
        ModifySelectionSnapshot(state.selection, [&](VoxelSelection& sel) {
            sel.ClearBox();
            sel.ToggleBlock(coord);
        });
        state.isSelectingBoxSecondCorner = false;
    });
    FocusCameraOnSelection();
    m_statusMessage = "選択中: " + std::to_string(m_selection.GetSelectedBlockCount()) + " 個";
}

void VoxelEditor3D::ClearSelection(bool recordHistory) {
    CancelTransientToolStates();
    if (recordHistory) {
        if (CommitStateChange("選択解除", nullptr, ClearSelectionInSnapshot)) {
            return;
        }
    }
    m_selection.Clear();
    m_isSelectingBoxSecondCorner = false;
}

bool VoxelEditor3D::ApplyHistoryStep(bool isUndo) {
    const bool canRun = isUndo ? m_history.CanUndo() : m_history.CanRedo();
    if (!canRun) {
        m_statusMessage = isUndo ? "Undoできる操作がありません" : "Redoできる操作がありません";
        return false;
    }
    const std::string label = isUndo ? m_history.GetUndoLabel() : m_history.GetRedoLabel();
    const bool succeeded = isUndo ? m_history.Undo(m_voxelMap) : m_history.Redo(m_voxelMap);
    if (succeeded) {
        CancelTransientToolStates();
        m_selection.PruneMissingBlocks(m_voxelMap);
        m_statusMessage = std::string(isUndo ? "Undo: " : "Redo: ") + label;
        return true;
    }
    return false;
}

bool VoxelEditor3D::Undo() {
    return ApplyHistoryStep(true);
}

bool VoxelEditor3D::Redo() {
    return ApplyHistoryStep(false);
}

} // namespace Core3D
