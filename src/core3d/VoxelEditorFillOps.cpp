#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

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
        m_statusMessage = "Fill failed: pick Origin, Plane XZ, and Height Y first";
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
        label,
        m_voxelMap,
        blocks,
        {});
    if (!cmd) {
        m_statusMessage = "Fill: no blocks changed";
        return false;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    afterState.fill.step = FillSelectionStep::Idle;

    if (ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState)) {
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
        m_statusMessage = "Clear region failed: pick fill region first";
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

    std::string label = "Clear Region (" + std::to_string(toRemove.size()) + ")";
    auto cmd = VoxelBatchCommand::CreateFromMutations(
        label,
        m_voxelMap,
        {},
        toRemove);
    if (!cmd) {
        return false;
    }

    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    afterState.fill.step = FillSelectionStep::Idle;

    if (ExecuteWithStateHistory(label, std::move(cmd), beforeState, afterState)) {
        m_statusMessage = "Cleared " + std::to_string(toRemove.size()) + " block(s) in fill region";
        return true;
    }
    return false;
}

void VoxelEditor3D::SetFillCorners(const VoxelCoord& cornerA, const VoxelCoord& cornerB, bool recordHistory) {
    if (recordHistory) {
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.toolMode = VoxelToolMode::Fill;
        if (afterState.isSelectingBoxSecondCorner) {
            VoxelSelection nextSel;
            nextSel.RestoreSnapshot(afterState.selection);
            nextSel.ClearBox();
            afterState.selection = nextSel.CaptureSnapshot();
            afterState.isSelectingBoxSecondCorner = false;
        }
        afterState.fill.step = FillSelectionStep::Ready;
        afterState.fill.cornerA = cornerA;
        afterState.fill.cornerB = cornerB;
        if (ExecuteWithStateHistory("Fill: Set Region", nullptr, beforeState, afterState)) {
            m_statusMessage = "Fill region updated";
            return;
        }
    }
    m_fillCornerA = cornerA;
    m_fillCornerB = cornerB;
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
    const auto beforeState = CaptureEditorStateSnapshot();
    auto afterState = beforeState;
    afterState.fill.shape = shape;
    ExecuteWithStateHistory(
        std::string("Fill Shape: ") + FillShapeToDisplayName(shape),
        nullptr,
        beforeState,
        afterState);
}

void VoxelEditor3D::ResetFillCorners(bool recordHistory) {
    CancelTransientToolStates();
    if (recordHistory) {
        const auto beforeState = CaptureEditorStateSnapshot();
        auto afterState = beforeState;
        afterState.fill.step = FillSelectionStep::Idle;
        afterState.fill.cornerA = { 0, 0, 0 };
        afterState.fill.cornerB = { 0, 0, 0 };
        if (ExecuteWithStateHistory("Fill: Reset Region", nullptr, beforeState, afterState)) {
            m_statusMessage = "Fill corners reset";
            return;
        }
    }
    m_fillStep = FillSelectionStep::Idle;
    m_fillCornerA = { 0, 0, 0 };
    m_fillCornerB = { 0, 0, 0 };
    m_statusMessage = "Fill corners reset";
}

} // namespace Core3D
