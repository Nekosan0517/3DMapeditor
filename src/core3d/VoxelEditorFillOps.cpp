#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Core3D {

std::optional<VoxelBounds> VoxelEditor3D::GetActiveFillBounds() const {
    switch (m_fillStep) {
        case FillSelectionStep::Idle:
            return std::nullopt;
        case FillSelectionStep::SelectPlaneXZ: {
            VoxelCoord endC = m_fillHoverPlaneCoord.value_or(m_fillCornerA);
            endC.y = m_fillCornerA.y;
            return VoxelBounds::FromCorners(m_fillCornerA, endC);
        }
        case FillSelectionStep::SelectHeightY: {
            VoxelCoord endC = m_fillCornerB;
            endC.y = m_fillHoverHeightY.value_or(m_fillCornerA.y);
            return VoxelBounds::FromCorners(m_fillCornerA, endC);
        }
        case FillSelectionStep::Ready:
            return VoxelBounds::FromCorners(m_fillCornerA, m_fillCornerB);
    }
    return std::nullopt;
}

bool VoxelEditor3D::ApplyFill() {
    auto bounds = GetActiveFillBounds();
    if (!bounds) {
        m_statusMessage = "一括配置失敗: 先に起点・XZ範囲・高さYを指定してください";
        return false;
    }

    VoxelBlock tmpl = MakePlacementTemplateBlock({});
    bool truncated = false;
    auto blocks = BuildFillBlocks(*bounds, m_fillShape, tmpl, &truncated);
    FilterBlocksToEditBounds(blocks);
    if (blocks.empty()) {
        m_statusMessage = "一括配置: 編集範囲内に配置対象がありません";
        return false;
    }

    std::string label = std::string("一括配置: ") + FillShapeToDisplayName(m_fillShape) +
        " (" + std::to_string(blocks.size()) + ")";

    auto cmd = VoxelBatchCommand::CreateFromMutations(
        label,
        m_voxelMap,
        blocks,
        {});
    if (!cmd) {
        m_statusMessage = "一括配置: 変更なし";
        return false;
    }

    const bool committed = CommitStateChange(label, std::move(cmd), [](VoxelEditorStateSnapshot& state) {
        state.fill.step = FillSelectionStep::Idle;
    });
    if (committed) {
        m_statusMessage = std::to_string(blocks.size()) + " 個を一括配置 [" +
            FillShapeToDisplayName(m_fillShape) + "]";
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

    std::vector<VoxelCoord> toRemove;
    for (const auto& block : m_voxelMap.GetAllBlocks()) {
        if (bounds->Contains(block.coord)) {
            toRemove.push_back(block.coord);
        }
    }

    if (toRemove.empty()) {
        m_statusMessage = "範囲消去: 範囲内にブロックがありません";
        return false;
    }

    std::string label = "範囲消去 (" + std::to_string(toRemove.size()) + ")";
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        label,
        m_voxelMap,
        {},
        toRemove);
    if (!cmd) {
        return false;
    }

    const bool committed = CommitStateChange(label, std::move(cmd), [](VoxelEditorStateSnapshot& state) {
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
    m_fillCornerA = clampedA;
    m_fillCornerB = clampedB;
    m_fillStep = FillSelectionStep::Ready;
}

void VoxelEditor3D::SetFillCornerA(const VoxelCoord& cornerA) {
    SetFillCorners(cornerA, m_fillCornerB, true);
}

void VoxelEditor3D::SetFillCornerB(const VoxelCoord& cornerB) {
    SetFillCorners(m_fillCornerA, cornerB, true);
}

void VoxelEditor3D::SetFillShape(VoxelFillShape shape) {
    if (m_fillShape == shape) {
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
            state.fill.step = FillSelectionStep::Idle;
            state.fill.cornerA = { 0, 0, 0 };
            state.fill.cornerB = { 0, 0, 0 };
        });
        if (committed) {
            m_statusMessage = "一括配置範囲をリセットしました";
            return;
        }
    }
    m_fillStep = FillSelectionStep::Idle;
    m_fillCornerA = { 0, 0, 0 };
    m_fillCornerB = { 0, 0, 0 };
    m_statusMessage = "一括配置範囲をリセットしました";
}

} // namespace Core3D
