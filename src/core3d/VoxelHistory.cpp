#include "core3d/VoxelHistory.h"

#include <unordered_map>

namespace Core3D {

VoxelBatchCommand::VoxelBatchCommand(std::string label, std::vector<VoxelChange> changes)
    : m_label(std::move(label)), m_changes(std::move(changes)) {
}

void VoxelBatchCommand::Execute(VoxelMap& map) {
    if (m_changes.size() == 1) {
        const auto& change = m_changes[0];
        if (change.after) {
            map.SetBlock(*change.after);
        }
        else {
            map.RemoveBlock(change.coord);
        }
        return;
    }

    // Two-phase atomic apply: clear all affected anchors first so moving/rotating/replacing
    // overlapping multi-blocks never clears newly registered occupancy bits.
    for (const auto& change : m_changes) {
        if (change.before || !change.after) {
            map.RemoveBlock(change.coord);
        }
    }
    for (const auto& change : m_changes) {
        if (change.after) {
            map.SetBlock(*change.after);
        }
    }
}

void VoxelBatchCommand::Unexecute(VoxelMap& map) {
    if (m_changes.size() == 1) {
        const auto& change = m_changes[0];
        if (change.before) {
            map.SetBlock(*change.before);
        }
        else {
            map.RemoveBlock(change.coord);
        }
        return;
    }

    for (auto it = m_changes.rbegin(); it != m_changes.rend(); ++it) {
        if (it->after || !it->before) {
            map.RemoveBlock(it->coord);
        }
    }
    for (auto it = m_changes.rbegin(); it != m_changes.rend(); ++it) {
        if (it->before) {
            map.SetBlock(*it->before);
        }
    }
}

std::unique_ptr<VoxelBatchCommand> VoxelBatchCommand::CreateFromMutations(
    std::string label,
    const VoxelMap& map,
    const std::vector<VoxelBlock>& blocksToSet,
    const std::vector<VoxelCoord>& coordsToRemove) {

    const size_t totalOps = blocksToSet.size() + coordsToRemove.size();
    if (totalOps == 0) {
        return nullptr;
    }

    // Fast path for single-block placement/removal (avoids unordered_map allocation).
    if (totalOps == 1) {
        if (!blocksToSet.empty()) {
            VoxelBlock target = blocksToSet[0];
            target.footprint = target.footprint.Sanitized();
            const VoxelBlock* existing = map.FindBlock(target.coord);
            if (existing && *existing == target) {
                return nullptr;
            }
            std::vector<VoxelChange> changes;
            changes.reserve(1);
            changes.push_back(VoxelChange{
                target.coord,
                existing ? std::optional<VoxelBlock>(*existing) : std::nullopt,
                std::move(target)
            });
            return std::make_unique<VoxelBatchCommand>(std::move(label), std::move(changes));
        }
        const VoxelCoord& coord = coordsToRemove[0];
        const VoxelBlock* existing = map.FindBlock(coord);
        if (!existing) {
            return nullptr;
        }
        std::vector<VoxelChange> changes;
        changes.reserve(1);
        changes.push_back(VoxelChange{ coord, *existing, std::nullopt });
        return std::make_unique<VoxelBatchCommand>(std::move(label), std::move(changes));
    }

    // Deduplicate final target state per coordinate (removals first, then sets).
    std::unordered_map<VoxelCoord, std::optional<VoxelBlock>, VoxelCoordHash> targetByCoord;
    targetByCoord.reserve(totalOps);

    for (const auto& coord : coordsToRemove) {
        targetByCoord[coord] = std::nullopt;
    }
    for (const auto& block : blocksToSet) {
        VoxelBlock sanitized = block;
        sanitized.footprint = sanitized.footprint.Sanitized();
        targetByCoord[sanitized.coord] = std::move(sanitized);
    }

    std::vector<VoxelChange> changes;
    changes.reserve(targetByCoord.size());

    for (auto& kv : targetByCoord) {
        const VoxelBlock* existing = map.FindBlock(kv.first);
        if (!existing && !kv.second.has_value()) {
            continue;
        }
        if (existing && kv.second.has_value() && *existing == *kv.second) {
            continue;
        }
        std::optional<VoxelBlock> before = existing ? std::optional<VoxelBlock>(*existing) : std::nullopt;
        changes.push_back(VoxelChange{ kv.first, std::move(before), std::move(kv.second) });
    }

    if (changes.empty()) {
        return nullptr;
    }

    return std::make_unique<VoxelBatchCommand>(std::move(label), std::move(changes));
}

VoxelStateCommand::VoxelStateCommand(
    std::string label,
    std::unique_ptr<VoxelBatchCommand> mapCommand,
    std::function<void()> applyAfterState,
    std::function<void()> applyBeforeState)
    : m_label(std::move(label))
    , m_mapCommand(std::move(mapCommand))
    , m_applyAfterState(std::move(applyAfterState))
    , m_applyBeforeState(std::move(applyBeforeState)) {
}

void VoxelStateCommand::Execute(VoxelMap& map) {
    if (m_mapCommand) {
        m_mapCommand->Execute(map);
    }
    if (m_applyAfterState) {
        m_applyAfterState();
    }
}

void VoxelStateCommand::Unexecute(VoxelMap& map) {
    if (m_mapCommand) {
        m_mapCommand->Unexecute(map);
    }
    if (m_applyBeforeState) {
        m_applyBeforeState();
    }
}

VoxelHistory::VoxelHistory(size_t maxEntries, size_t maxTotalChanges)
    : m_maxEntries(maxEntries > 0 ? maxEntries : DEFAULT_MAX_HISTORY)
    , m_maxTotalChanges(maxTotalChanges > 0 ? maxTotalChanges : DEFAULT_MAX_TOTAL_CHANGES) {
}

void VoxelHistory::Clear() {
    m_undoStack.clear();
    m_redoStack.clear();
    m_totalUndoChanges = 0;
}

void VoxelHistory::TrimUndoStack() {
    while (m_undoStack.size() > m_maxEntries ||
           (m_undoStack.size() > 1 && m_totalUndoChanges > m_maxTotalChanges)) {
        const size_t removed = m_undoStack.front() ? m_undoStack.front()->GetChangeCount() : 0;
        m_totalUndoChanges = (removed <= m_totalUndoChanges) ? (m_totalUndoChanges - removed) : 0;
        m_undoStack.pop_front();
    }
}

bool VoxelHistory::Execute(std::unique_ptr<IVoxelCommand> command, VoxelMap& map) {
    if (!command) {
        return false;
    }
    command->Execute(map);
    m_totalUndoChanges += command->GetChangeCount();
    m_undoStack.push_back(std::move(command));
    TrimUndoStack();
    m_redoStack.clear();
    return true;
}

bool VoxelHistory::Undo(VoxelMap& map) {
    if (m_undoStack.empty()) {
        return false;
    }
    auto cmd = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    if (!cmd) {
        return false;
    }
    const size_t count = cmd->GetChangeCount();
    m_totalUndoChanges = (count <= m_totalUndoChanges) ? (m_totalUndoChanges - count) : 0;
    cmd->Unexecute(map);
    m_redoStack.push_back(std::move(cmd));
    return true;
}

bool VoxelHistory::Redo(VoxelMap& map) {
    if (m_redoStack.empty()) {
        return false;
    }
    auto cmd = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    if (!cmd) {
        return false;
    }
    cmd->Execute(map);
    m_totalUndoChanges += cmd->GetChangeCount();
    m_undoStack.push_back(std::move(cmd));
    TrimUndoStack();
    return true;
}

std::string VoxelHistory::GetUndoLabel() const {
    return (m_undoStack.empty() || !m_undoStack.back()) ? std::string{} : m_undoStack.back()->GetLabel();
}

std::string VoxelHistory::GetRedoLabel() const {
    return (m_redoStack.empty() || !m_redoStack.back()) ? std::string{} : m_redoStack.back()->GetLabel();
}

} // namespace Core3D
