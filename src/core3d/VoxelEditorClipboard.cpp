#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include <string>

namespace Core3D {

bool VoxelEditor3D::CopySelection() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        m_statusMessage = "コピー失敗: ブロックが選択されていません";
        return false;
    }

    m_clipboard.CopyFrom(blocks);
    m_statusMessage = std::to_string(blocks.size()) + " 個をコピー [" +
        FormatDimensions(m_clipboard.GetDimensions()) + "]";
    return true;
}

bool VoxelEditor3D::CutSelection() {
    auto blocks = m_selection.CollectSelectedBlocks(m_voxelMap);
    if (blocks.empty()) {
        m_statusMessage = "コピー失敗: ブロックが選択されていません";
        return false;
    }

    m_clipboard.CopyFrom(blocks);
    const auto coords = ExtractCoords(blocks);
    if (CommitMapMutations("切取 (" + std::to_string(coords.size()) + "個)", {}, coords, ClearSelectionInSnapshot)) {
        m_statusMessage = std::to_string(coords.size()) + " 個を切り取りました";
        return true;
    }
    return false;
}

bool VoxelEditor3D::EnterPasteMode() {
    if (m_clipboard.IsEmpty()) {
        m_statusMessage = "貼付失敗: クリップボードが空です";
        return false;
    }
    SetToolMode(VoxelToolMode::Paste);
    m_statusMessage = "貼付モード (" + std::to_string(m_clipboard.GetBlockCount()) +
        "個) - 左クリックで配置 / A・Dで回転";
    return true;
}

bool VoxelEditor3D::PasteAt(const VoxelCoord& anchorCoord) {
    if (m_clipboard.IsEmpty()) {
        return false;
    }

    auto placed = m_clipboard.InstantiateAt(anchorCoord);
    FilterBlocksToEditBounds(placed);
    if (placed.empty()) {
        m_statusMessage = "貼付失敗: 編集範囲内に収まるブロックがありません";
        return false;
    }

    const BatchValidationResult val = m_voxelMap.ValidateBatchMutation(placed, {});
    if (!val.valid) {
        m_statusMessage = "貼付失敗: 他のブロックと重なるため貼り付けできません (" +
            std::to_string(val.mapConflictCount + val.selfConflictCount) + " 件衝突)";
        return false;
    }

    if (CommitMapMutations("貼付 (" + std::to_string(placed.size()) + "個)", placed, {}, ClearSelectionInSnapshot)) {
        m_statusMessage = std::to_string(placed.size()) + " 個を " + FormatCoord(anchorCoord) + " に貼付";
        return true;
    }
    return false;
}

void VoxelEditor3D::RotateClipboard(bool clockwise) {
    if (m_clipboard.IsEmpty()) {
        return;
    }
    m_clipboard.RotateY(clockwise);
    m_statusMessage = std::string(clockwise ? "クリップボードを +90° 回転 [" : "クリップボードを -90° 回転 [") +
        FormatDimensions(m_clipboard.GetDimensions()) + "]";
}

} // namespace Core3D

