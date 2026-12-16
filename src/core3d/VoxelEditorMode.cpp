#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/BlockEditorSession.h"
#include "core3d/VoxelFootprint.h"
#include "core3d/VoxelOrientation.h"
#include "core3d/VoxelTransform.h"
#include <algorithm>
#include <string>
#include <vector>

namespace Core3D {

void VoxelEditor3D::ResetCameraToDefault() {
    if (m_editBounds) {
        const auto size = m_editBounds->GetSize();
        const int maxDim = (std::max)({ size.x, size.y, size.z });
        const float dist = (std::max)(12.0f, static_cast<float>(maxDim) * 1.85f * m_voxelMap.GetVoxelSize());
        const Vec3 c = BoundsToWorldCenter(*m_editBounds, m_voxelMap.GetVoxelSize());
        m_camera.ResetTo(VGet(c.x, c.y, c.z), dist);
    }
    else {
        m_camera.Reset();
    }
}

void VoxelEditor3D::OnActivated() {
    CancelTransientToolStates();
    m_input.SyncOnActivated();
    m_camera.ResetInputAnchor();
}

void VoxelEditor3D::SyncInputAfterModal() {
    m_input.SyncAfterModal();
    m_camera.ResetInputAnchor();
}

std::string VoxelEditor3D::GetSelectedBlockId() const {
    const BlockDefinition* def = GetSelectedBlockDefinition();
    return def ? def->id : std::string{};
}

void VoxelEditor3D::SyncSelectedBlockById(const std::string& preferredBlockId) {
    const auto& defs = m_registry.GetAll();
    if (defs.empty()) {
        m_selectedBlockIndex = 0;
        if (m_rotateOverlay.active && m_rotateOverlay.isPlacementTarget) {
            CloseRotateGizmo();
        }
        return;
    }
    if (!preferredBlockId.empty()) {
        const int idx = m_registry.FindIndex(preferredBlockId);
        if (idx >= 0) {
            m_selectedBlockIndex = static_cast<size_t>(idx);
            if (!IsSelectedBlockOrientable() && m_rotateOverlay.active && m_rotateOverlay.isPlacementTarget) {
                CloseRotateGizmo();
            }
            return;
        }
    }
    m_selectedBlockIndex = (std::min)(m_selectedBlockIndex, defs.size() - 1);
    if (!IsSelectedBlockOrientable() && m_rotateOverlay.active && m_rotateOverlay.isPlacementTarget) {
        CloseRotateGizmo();
    }
}

void VoxelEditor3D::SetPlacementFacing(BlockFacing facing) {
    m_placementFacing = facing;
    if (IsHorizontalFacing(facing)) {
        m_lastHorizontalPlacementFacing = facing;
    }
}

void VoxelEditor3D::RotatePlacementAroundWorldAxis(RotateAxis axis, int quarterSteps) {
    RotateBlockAroundWorldAxis(m_placementFacing, m_placementTurn, axis, quarterSteps);
    if (IsHorizontalFacing(m_placementFacing)) {
        m_lastHorizontalPlacementFacing = m_placementFacing;
    }
}

bool VoxelEditor3D::IsSelectedBlockOrientable() const {
    if (m_colorPaintMode) {
        return false;
    }
    const BlockDefinition* def = GetSelectedBlockDefinition();
    return def != nullptr && (def->hasOrientation || !def->footprint.Sanitized().IsUnit());
}

bool VoxelEditor3D::IsBlockOrientable(const VoxelBlock& block) const {
    if (m_colorPaintMode || block.useCustomColor) {
        return false;
    }
    if (!block.footprint.Sanitized().IsUnit()) {
        return true;
    }
    if (const BlockDefinition* def = m_registry.Find(block.blockId)) {
        return def->hasOrientation || !def->footprint.Sanitized().IsUnit();
    }
    return block.hasOrientation;
}

void VoxelEditor3D::SetColorPaintMode(bool enabled) {
    m_colorPaintMode = enabled;
}

bool VoxelEditor3D::PickColorAt(const VoxelCoord& coord) {
    const VoxelBlock* existing = m_voxelMap.FindOccupyingBlock(coord);
    if (!existing) {
        return false;
    }
    if (existing->useCustomColor) {
        m_paintColor = existing->customColor;
        m_paintEmissive = existing->isEmissive;
    }
    else if (const BlockDefinition* def = m_registry.Find(existing->blockId)) {
        m_paintColor = def->color;
        m_paintEmissive = def->light.enabled;
    }
    else {
        return false;
    }
    m_statusMessage = "色を取得: RGB(" +
        std::to_string(m_paintColor.r) + ", " +
        std::to_string(m_paintColor.g) + ", " +
        std::to_string(m_paintColor.b) + ")" +
        (m_paintEmissive ? " [発光]" : "");
    return true;
}

bool VoxelEditor3D::PickColorFromHoveredOrSelected() {
    if (m_hoverHit && PickColorAt(m_hoverHit->hitCoord)) {
        return true;
    }
    if (auto primary = m_selection.GetPrimaryCoord(); primary && PickColorAt(*primary)) {
        return true;
    }
    m_statusMessage = "スポイト: ボクセルにカーソルを合わせてください";
    return false;
}

namespace {

template <typename MutatorFn>
size_t CollectEditableMutations(
    const VoxelSelection& selection,
    const VoxelMap& map,
    const std::optional<VoxelBounds>& editBounds,
    std::vector<VoxelBlock>& outChanged,
    MutatorFn&& mutator) {

    auto blocks = selection.CollectSelectedBlocks(map);
    outChanged.reserve(blocks.size());
    for (auto& b : blocks) {
        if (editBounds && !editBounds->Contains(b.coord)) {
            continue;
        }
        if (mutator(b)) {
            outChanged.push_back(std::move(b));
        }
    }
    return outChanged.size();
}

} // namespace

bool VoxelEditor3D::PaintSelectedBlocks(const ColorRGB& color) {
    m_paintColor = color;
    if (!m_colorPaintMode) return false;

    std::vector<VoxelBlock> changed;
    CollectEditableMutations(m_selection, m_voxelMap, m_editBounds, changed, [&](VoxelBlock& b) {
        if (b.blockId == BlockEditorSession::kPaintVoxelBlockId &&
            !b.hasOrientation && b.useCustomColor && b.customColor == color) {
            return false;
        }
        b.blockId = BlockEditorSession::kPaintVoxelBlockId;
        b.hasOrientation = false;
        b.useCustomColor = true;
        b.customColor = color;
        return true;
    });
    if (changed.empty()) return false;

    if (CommitMapMutations("色変更 (" + std::to_string(changed.size()) + "個)", changed, {})) {
        m_statusMessage = "選択ブロック " + std::to_string(changed.size()) + " 個の色を変更";
        return true;
    }
    return false;
}

bool VoxelEditor3D::SetSelectedBlocksEmissive(bool emissive) {
    m_paintEmissive = emissive;
    if (!m_colorPaintMode) return false;

    std::vector<VoxelBlock> changed;
    CollectEditableMutations(m_selection, m_voxelMap, m_editBounds, changed, [&](VoxelBlock& b) {
        if (b.isEmissive == emissive) return false;
        b.isEmissive = emissive;
        return true;
    });
    if (changed.empty()) return false;

    const std::string action = emissive ? "発光設定" : "発光解除";
    if (CommitMapMutations(action + " (" + std::to_string(changed.size()) + "個)", changed, {})) {
        m_statusMessage = "選択ブロック " + std::to_string(changed.size()) + " 個を" +
            (emissive ? "発光に設定" : "通常に戻しました");
        return true;
    }
    return false;
}

void VoxelEditor3D::SetEditBounds(std::optional<VoxelBounds> bounds) {
    m_editBounds = bounds;
    if (m_editBounds) {
        const auto sz = m_editBounds->GetSize();
        const int maxDim = (std::max)({ sz.x, sz.y, sz.z });
        m_gridOptions.gridHalfExtent = (std::max)(16, maxDim + 2);
        m_activeLayerY = ClampLayerY(m_activeLayerY);
    }
}

bool VoxelEditor3D::IsCoordEditable(const VoxelCoord& coord) const {
    return !m_editBounds || m_editBounds->Contains(coord);
}

bool VoxelEditor3D::IsBoundsEditable(const VoxelBounds& bounds) const {
    return !m_editBounds || m_editBounds->Contains(bounds);
}

VoxelCoord VoxelEditor3D::ClampCoordToEditBounds(const VoxelCoord& coord) const {
    if (!m_editBounds) {
        return coord;
    }
    return {
        std::clamp(coord.x, m_editBounds->min.x, m_editBounds->max.x),
        std::clamp(coord.y, m_editBounds->min.y, m_editBounds->max.y),
        std::clamp(coord.z, m_editBounds->min.z, m_editBounds->max.z)
    };
}

int VoxelEditor3D::ClampLayerY(int layerY) const {
    if (!m_editBounds) {
        return layerY;
    }
    return std::clamp(layerY, m_editBounds->min.y, m_editBounds->max.y);
}

void VoxelEditor3D::FilterBlocksToEditBounds(std::vector<VoxelBlock>& blocks) const {
    if (!m_editBounds) {
        return;
    }
    blocks.erase(
        std::remove_if(blocks.begin(), blocks.end(), [this](const VoxelBlock& b) {
            return !m_editBounds->Contains(GetBlockOccupiedBounds(b));
        }),
        blocks.end());
}

VoxelCoord VoxelEditor3D::ClampMoveDeltaToEditBounds(const VoxelCoord& delta) const {
    if (!m_editBounds) {
        return delta;
    }
    auto selBounds = m_selection.GetSelectedOccupiedBounds(m_voxelMap);
    if (!selBounds) {
        return delta;
    }
    const int minDx = m_editBounds->min.x - selBounds->min.x;
    const int maxDx = m_editBounds->max.x - selBounds->max.x;
    const int minDy = m_editBounds->min.y - selBounds->min.y;
    const int maxDy = m_editBounds->max.y - selBounds->max.y;
    const int minDz = m_editBounds->min.z - selBounds->min.z;
    const int maxDz = m_editBounds->max.z - selBounds->max.z;
    return {
        std::clamp(delta.x, minDx, maxDx),
        std::clamp(delta.y, minDy, maxDy),
        std::clamp(delta.z, minDz, maxDz)
    };
}

size_t VoxelEditor3D::TrimBlocksToEditBounds() {
    if (!m_editBounds) {
        return 0;
    }
    std::vector<VoxelCoord> outside;
    for (const auto& [coord, block] : m_voxelMap.GetBlockMap()) {
        if (!m_editBounds->Contains(GetBlockOccupiedBounds(block))) {
            outside.push_back(coord);
        }
    }
    if (outside.empty()) {
        m_selection.PruneMissingBlocks(m_voxelMap);
        return 0;
    }
    // Intentionally bypass undo history and reset session state when shrinking bounds so Undo cannot restore out-of-bounds blocks.
    for (const auto& coord : outside) {
        m_voxelMap.RemoveBlock(coord);
    }
    ResetEditorSessionState();
    return outside.size();
}

} // namespace Core3D
