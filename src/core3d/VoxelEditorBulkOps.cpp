#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "core3d/MapJsonSerializer.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelFootprint.h"
#include <string>
#include <vector>

namespace Core3D {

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
        const auto existingCoords = m_voxelMap.GetAllCoords();
        if (!CommitMapMutations("デモ配置", demoBlocks, existingCoords, ClearSelectionInSnapshot)) {
            ClearSelection(true);
        }
    }
    else {
        m_voxelMap.Clear();
        for (const auto& b : demoBlocks) {
            m_voxelMap.SetBlock(b);
        }
        ResetEditorSessionState();
    }

    m_statusMessage = "デモシーンを配置しました";
}

void VoxelEditor3D::ClearMap() {
    if (m_voxelMap.GetBlockCount() == 0) {
        m_statusMessage = "マップは既に空です";
        return;
    }

    const auto allCoords = m_voxelMap.GetAllCoords();
    if (CommitMapMutations("全消去", {}, allCoords, ClearSelectionInSnapshot)) {
        m_statusMessage = "マップを全消去しました";
    }
}

bool VoxelEditor3D::SaveToJson(const std::string& path) {
    const bool ok = MapJsonSerializer::SaveVoxelMap(path, m_voxelMap);
    m_statusMessage = ok ? ("保存完了: " + path) : "JSON保存に失敗しました";
    return ok;
}

bool VoxelEditor3D::LoadFromJson(const std::string& path) {
    const bool ok = MapJsonSerializer::LoadVoxelMap(path, m_voxelMap);
    if (ok) {
        ResetEditorSessionState();
        m_statusMessage = std::to_string(m_voxelMap.GetBlockCount()) + " 個を読み込みました";
    }
    else {
        m_statusMessage = "JSON読込に失敗しました";
    }
    return ok;
}

bool VoxelEditor3D::RegisterModelBlock(
    const std::string& path,
    const ModelPlacementTransform& transform,
    const std::string& displayNameOverride,
    BlockFootprint footprint) {

    std::string err;
    auto loaded = m_modelCache.GetOrLoad(path, &err);
    if (!loaded) {
        m_statusMessage = "モデル読込失敗: " + err;
        return false;
    }

    const std::string stem = PathUtils::PathToUtf8(PathUtils::PathFromUtf8(path).stem());
    const std::string blockId = "model_" + stem;
    const std::string displayName = displayNameOverride.empty()
        ? ("モデル: " + stem + "（向き対応）")
        : displayNameOverride;

    BlockDefinition def;
    def.id = blockId;
    def.displayName = displayName;
    def.color = { 230, 210, 140 };
    def.hasOrientation = true;
    def.defaultModelPath = path;
    def.sourceKind = BlockSourceKind::ExternalModel;
    def.sourceFilePath = path;
    def.footprint = footprint.Sanitized();
    def.modelTransform = ModelPlacement::Sanitize(transform);

    m_registry.Register(def);
    SyncSelectedBlockById(blockId);
    m_statusMessage = "モデル登録完了 (" + std::to_string(loaded->totalTriangles) + " 三角形): " + stem;
    return true;
}

BlockReplaceScopeInfo VoxelEditor3D::ResolveReplaceScope() const {
    if (m_toolMode == VoxelToolMode::Fill) {
        if (auto fillBounds = GetActiveFillBounds()) {
            return { BlockReplaceScope::FillRange, *fillBounds, 0 };
        }
    }
    if (!m_isSelectingBoxSecondCorner) {
        if (auto boxBounds = m_selection.GetBoxBounds()) {
            return { BlockReplaceScope::SelectionBox, *boxBounds, m_selection.GetSelectedBlockCount() };
        }
    }
    if (m_selection.HasSelectedBlocks()) {
        return {
            BlockReplaceScope::SelectedBlocks,
            m_selection.GetSelectedBounds(),
            m_selection.GetSelectedBlockCount()
        };
    }
    return { BlockReplaceScope::AllMap, std::nullopt, 0 };
}

namespace {

template <typename Fn>
void ForEachBlockInReplaceScope(
    const BlockReplaceScopeInfo& scopeInfo,
    const VoxelMap& map,
    const VoxelSelection& selection,
    Fn&& fn) {

    switch (scopeInfo.scope) {
        case BlockReplaceScope::FillRange:
        case BlockReplaceScope::SelectionBox:
            if (scopeInfo.bounds) {
                for (const VoxelCoord& coord : map.GetAnchorsInBounds(*scopeInfo.bounds)) {
                    if (const VoxelBlock* block = map.FindBlock(coord)) {
                        fn(*block);
                    }
                }
            }
            break;
        case BlockReplaceScope::SelectedBlocks:
            for (const VoxelCoord& coord : selection.GetSelectedCoordSet()) {
                if (const VoxelBlock* block = map.FindBlock(coord)) {
                    fn(*block);
                }
            }
            break;
        case BlockReplaceScope::AllMap:
            for (const auto& [coord, block] : map.GetBlockMap()) {
                fn(block);
            }
            break;
    }
}

} // namespace

size_t VoxelEditor3D::CountReplaceTargets(const std::string& sourceBlockId) const {
    if (m_colorPaintMode || sourceBlockId.empty()) {
        return 0;
    }

    const BlockReplaceScopeInfo scopeInfo = ResolveReplaceScope();
    size_t count = 0;
    ForEachBlockInReplaceScope(scopeInfo, m_voxelMap, m_selection, [&](const VoxelBlock& block) {
        if (block.blockId == sourceBlockId && IsCoordEditable(block.coord)) {
            ++count;
        }
    });
    return count;
}

size_t VoxelEditor3D::ReplaceBlocks(
    const std::string& sourceBlockId,
    const std::string& targetBlockId,
    bool preserveOrientation) {

    if (m_colorPaintMode) {
        m_statusMessage = "ブロック置換はマップ編集モード専用です";
        return 0;
    }
    if (sourceBlockId.empty() || targetBlockId.empty()) {
        m_statusMessage = "ブロック置換失敗: 置換元と置換先を指定してください";
        return 0;
    }
    if (sourceBlockId == targetBlockId) {
        m_statusMessage = "ブロック置換: 置換元と置換先が同じブロックです";
        return 0;
    }

    const BlockDefinition* targetDef = m_registry.Find(targetBlockId);
    if (!targetDef) {
        m_statusMessage = "ブロック置換失敗: 置換先ブロックが見つかりません";
        return 0;
    }

    const BlockDefinition* sourceDef = m_registry.Find(sourceBlockId);
    const std::string sourceLabel = sourceDef ? sourceDef->displayName : sourceBlockId;
    const std::string targetLabel = targetDef->displayName;

    const BlockReplaceScopeInfo scopeInfo = ResolveReplaceScope();
    std::vector<VoxelBlock> replaced;
    size_t outOfBoundsCount = 0;

    ForEachBlockInReplaceScope(scopeInfo, m_voxelMap, m_selection, [&](const VoxelBlock& src) {
        if (src.blockId != sourceBlockId || !IsCoordEditable(src.coord)) {
            return;
        }
        VoxelBlock next;
        next.coord = src.coord;
        next.blockId = targetDef->id;
        next.footprint = targetDef->footprint.Sanitized();
        if (targetDef->sourceKind == BlockSourceKind::ExternalModel) {
            next.modelPath = targetDef->defaultModelPath;
        }
        next.hasOrientation = targetDef->hasOrientation || !next.footprint.IsUnit();
        if (next.hasOrientation) {
            if (preserveOrientation && src.hasOrientation) {
                next.facing = src.facing;
                next.quarterTurn = src.quarterTurn;
            }
            else {
                next.facing = m_placementFacing;
                next.quarterTurn = m_placementTurn;
            }
        }
        VoxelBounds nextBounds;
        if (!TryComputeOccupiedBounds(next.coord, next.footprint, next.facing, next.quarterTurn, nextBounds) ||
            !IsBoundsEditable(nextBounds)) {
            ++outOfBoundsCount;
            return;
        }
        next.metadata = src.metadata;
        replaced.push_back(std::move(next));
    });

    if (outOfBoundsCount > 0) {
        m_statusMessage = "ブロック置換失敗: 置換後のサイズが編集範囲をはみ出します (" +
            std::to_string(outOfBoundsCount) + " 件)";
        return 0;
    }

    if (replaced.empty()) {
        m_statusMessage = "置換対象なし: 指定範囲内に「" + sourceLabel + "」がありません";
        return 0;
    }

    const BatchValidationResult val = m_voxelMap.ValidateBatchMutation(replaced, {});
    if (!val.valid) {
        m_statusMessage = "ブロック置換失敗: 置換後のサイズが他ブロックと衝突します (既存衝突 " +
            std::to_string(val.mapConflictCount) + " / 相互衝突 " +
            std::to_string(val.selfConflictCount) + ")";
        return 0;
    }

    const char* scopeName = "マップ全体";
    switch (scopeInfo.scope) {
        case BlockReplaceScope::FillRange: scopeName = "一括配置範囲内"; break;
        case BlockReplaceScope::SelectionBox: scopeName = "選択範囲内"; break;
        case BlockReplaceScope::SelectedBlocks: scopeName = "選択ブロック内"; break;
        case BlockReplaceScope::AllMap: scopeName = "マップ全体"; break;
    }

    const std::string label = "ブロック置換: " + sourceLabel + " -> " + targetLabel +
        " (" + std::to_string(replaced.size()) + ")";
    if (!CommitMapMutations(label, replaced, {})) {
        m_statusMessage = "ブロック置換: 変更なし";
        return 0;
    }

    m_statusMessage = sourceLabel + " → " + targetLabel + " に " +
        std::to_string(replaced.size()) + " 個置換しました (" + scopeName + ")";
    return replaced.size();
}

} // namespace Core3D
