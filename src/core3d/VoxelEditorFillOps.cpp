#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include <string>
#include <vector>

namespace Core3D {

std::optional<VoxelBounds> VoxelEditor3D::GetActiveFillBounds() const {
    const auto& fs = m_fillTool.state;
    switch (fs.step) {
        case FillSelectionStep::Idle:
            return std::nullopt;
        case FillSelectionStep::SelectPlaneXZ: {
            VoxelCoord endC = m_fillTool.hoverPlaneCoord.value_or(fs.cornerA);
            endC.y = fs.cornerA.y;
            return VoxelBounds::FromCorners(fs.cornerA, endC);
        }
        case FillSelectionStep::SelectHeightY: {
            VoxelCoord endC = fs.cornerB;
            endC.y = m_fillTool.hoverHeightY.value_or(fs.cornerA.y);
            return VoxelBounds::FromCorners(fs.cornerA, endC);
        }
        case FillSelectionStep::Ready:
            return VoxelBounds::FromCorners(fs.cornerA, fs.cornerB);
    }
    return std::nullopt;
}

bool VoxelEditor3D::ApplyFill() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "一括配置失敗: 先に起点・XZ範囲・高さYを指定してください";
        return false;
    }

    const VoxelFillShape shape = m_fillTool.state.shape;
    const VoxelBlock tmpl = MakePlacementTemplateBlock({});
    bool truncated = false;
    auto blocks = BuildFillBlocks(*bounds, shape, tmpl, &truncated);
    FilterBlocksToEditBounds(blocks);
    if (blocks.empty()) {
        m_statusMessage = tmpl.footprint.IsUnit()
            ? "一括配置: 編集範囲内に配置対象がありません"
            : ("一括配置失敗: 指定範囲がブロックサイズ (" + FormatFootprint(tmpl.footprint) + ") より小さいか範囲外です");
        return false;
    }

    const BatchValidationResult val = m_voxelMap.ValidateBatchMutation(blocks, {});
    if (!val.valid) {
        m_statusMessage = "一括配置失敗: 既存ブロックと重なります (" +
            std::to_string(val.mapConflictCount + val.selfConflictCount) + " 件衝突)";
        return false;
    }

    const std::string label = std::string("一括配置: ") + FillShapeToDisplayName(shape) +
        " (" + std::to_string(blocks.size()) + ")";
    const bool committed = CommitMapMutations(label, blocks, {}, [](VoxelEditorStateSnapshot& state) {
        state.fill.step = FillSelectionStep::Idle;
    });
    if (committed) {
        m_statusMessage = std::to_string(blocks.size()) + " 個を一括配置 [" +
            FillShapeToDisplayName(shape) + "]";
        if (truncated) {
            m_statusMessage += "（上限に達しました）";
        }
        return true;
    }
    m_statusMessage = "一括配置: 変更なし";
    return false;
}

bool VoxelEditor3D::ClearFillRegion() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "範囲消去失敗: 先に範囲を指定してください";
        return false;
    }

    const std::vector<VoxelCoord> toRemove = m_voxelMap.GetAnchorsInBounds(*bounds);

    if (toRemove.empty()) {
        m_statusMessage = "範囲消去: 範囲内にブロックがありません";
        return false;
    }

    const std::string label = "範囲消去 (" + std::to_string(toRemove.size()) + ")";
    const bool committed = CommitMapMutations(label, {}, toRemove, [](VoxelEditorStateSnapshot& state) {
        state.fill.step = FillSelectionStep::Idle;
    });
    if (committed) {
        m_statusMessage = "範囲内の " + std::to_string(toRemove.size()) + " 個を消去";
        return true;
    }
    return false;
}

void VoxelEditor3D::SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB, bool recordHistory) {
    const VoxelCoord clampedA = ClampCoordToEditBounds(cornerA);
    const VoxelCoord clampedB = ClampCoordToEditBounds(cornerB);
    if (recordHistory) {
        const bool committed = CommitStateChange("一括配置: 範囲設定", nullptr, [&](VoxelEditorStateSnapshot& state) {
            state.toolMode = VoxelToolMode::Fill;
            if (state.isSelectingBoxSecondCorner) {
                ModifySelectionSnapshot(state.selection, [](VoxelSelection& sel) {
                    sel.ClearBox();
                });
                state.isSelectingBoxSecondCorner = false;
            }
            state.fill.step = FillSelectionStep::Ready;
            state.fill.cornerA = clampedA;
            state.fill.cornerB = clampedB;
        });
        if (committed) {
            m_statusMessage = "一括配置範囲を更新しました";
            return;
        }
    }
    m_fillTool.state.cornerA = clampedA;
    m_fillTool.state.cornerB = clampedB;
    m_fillTool.state.step = FillSelectionStep::Ready;
}

void VoxelEditor3D::SetFillCornerA(const VoxelCoord& cornerA) {
    SetFillCorners(cornerA, m_fillTool.state.cornerB, true);
}

void VoxelEditor3D::SetFillCornerB(const VoxelCoord& cornerB) {
    SetFillCorners(m_fillTool.state.cornerA, cornerB, true);
}

void VoxelEditor3D::SetFillShape(VoxelFillShape shape) {
    if (m_fillTool.state.shape == shape) {
        return;
    }
    CommitStateChange(
        std::string("一括配置形状: ") + FillShapeToDisplayName(shape),
        nullptr,
        [shape](VoxelEditorStateSnapshot& state) {
            state.fill.shape = shape;
        });
}

void VoxelEditor3D::ResetFillCorners(bool recordHistory) {
    CancelTransientToolStates();
    if (recordHistory) {
        const bool committed = CommitStateChange("一括配置: 範囲リセット", nullptr, [](VoxelEditorStateSnapshot& state) {
            state.fill.Reset();
        });
        if (committed) {
            m_statusMessage = "一括配置範囲をリセットしました";
            return;
        }
    }
    m_fillTool.state.Reset();
    m_statusMessage = "一括配置範囲をリセットしました";
}

} // namespace Core3D
