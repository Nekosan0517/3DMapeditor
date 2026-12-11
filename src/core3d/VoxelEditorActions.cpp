#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"
#include "core3d/BlockEditorSession.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTransform.h"
#include <string>
#include <vector>

namespace Core3D {

VoxelBlock VoxelEditor3D::MakePlacementTemplateBlock(const VoxelCoord& coord) const {
    VoxelBlock block;
    block.coord = coord;

    if (m_colorPaintMode) {
        block.blockId = BlockEditorSession::kPaintVoxelBlockId;
        block.hasOrientation = false;
        block.useCustomColor = true;
        block.isEmissive = m_paintEmissive;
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

    const VoxelBlock block = MakePlacementTemplateBlock(coord);
    const bool committed = CommitMapMutations(
        "配置: " + displayName,
        { block },
        {},
        [&](VoxelEditorStateSnapshot& state) {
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

    return CommitMapMutations(
        "ブロック削除",
        {},
        { coord },
        [&](VoxelEditorStateSnapshot& state) {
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
    if (CommitMapMutations("削除 (" + std::to_string(coords.size()) + "個)", {}, coords, ClearSelectionInSnapshot)) {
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

    return CommitMapMutations(
        std::string("ブロック回転 (") + OrientStepToString(step) + ")",
        { rotated },
        {});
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

    if (CommitMapMutations(std::string("選択回転 (") + OrientStepToString(step) + ")", blocks, {})) {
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

    std::optional<VoxelBounds> movedBox;
    if (auto oldBox = m_selection.GetBoxBounds()) {
        movedBox = oldBox->Translated(delta);
    }

    const bool committed = CommitMapMutations(
        "移動 (" + std::to_string(movedBlocks.size()) + "個)",
        movedBlocks,
        oldCoords,
        [&](VoxelEditorStateSnapshot& state) {
            ReplaceSelectionInSnapshot(state, movedBlocks, movedBox);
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
        m_camera.FocusOn(BoundsToWorldCenter(*bounds, m_voxelMap.GetVoxelSize()));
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

} // namespace Core3D
