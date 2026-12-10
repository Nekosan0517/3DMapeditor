#pragma once

#include "core3d/VoxelMap.h"
#include "core3d/VoxelTypes.h"
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

// Single-voxel state transition used for lossless Undo / Redo.
struct VoxelChange {
    VoxelCoord coord{};
    std::optional<VoxelBlock> before;
    std::optional<VoxelBlock> after;
};

// Command interface for all undoable 3D voxel map mutations.
class IVoxelCommand {
public:
    virtual ~IVoxelCommand() = default;
    virtual void Execute(VoxelMap& map) = 0;
    virtual void Unexecute(VoxelMap& map) = 0;
    virtual const std::string& GetLabel() const = 0;
    virtual size_t GetChangeCount() const { return 1; }
};

// Atomic batch command supporting any combination of placements, overwrites, rotations, and removals.
class VoxelBatchCommand : public IVoxelCommand {
public:
    VoxelBatchCommand(std::string label, std::vector<VoxelChange> changes);

    void Execute(VoxelMap& map) override;
    void Unexecute(VoxelMap& map) override;
    const std::string& GetLabel() const override { return m_label; }
    size_t GetChangeCount() const override { return m_changes.size(); }

    // Helper: snapshots current map state for all affected coordinates and builds an atomic command.
    static std::unique_ptr<VoxelBatchCommand> CreateFromMutations(
        std::string label,
        const VoxelMap& map,
        const std::vector<VoxelBlock>& blocksToSet,
        const std::vector<VoxelCoord>& coordsToRemove);

private:
    std::string m_label;
    std::vector<VoxelChange> m_changes;
};

// Command combining an optional VoxelBatchCommand with editor state (selection / fill / tool) undo/redo callbacks.
class VoxelStateCommand : public IVoxelCommand {
public:
    VoxelStateCommand(
        std::string label,
        std::unique_ptr<VoxelBatchCommand> mapCommand,
        std::function<void()> applyAfterState,
        std::function<void()> applyBeforeState);

    void Execute(VoxelMap& map) override;
    void Unexecute(VoxelMap& map) override;
    const std::string& GetLabel() const override { return m_label; }
    size_t GetChangeCount() const override { return m_mapCommand ? m_mapCommand->GetChangeCount() : 1; }

private:
    std::string m_label;
    std::unique_ptr<VoxelBatchCommand> m_mapCommand;
    std::function<void()> m_applyAfterState;
    std::function<void()> m_applyBeforeState;
};

// Undo / Redo history manager for 3D voxel editing.
class VoxelHistory {
public:
    static constexpr size_t DEFAULT_MAX_HISTORY = 200;
    static constexpr size_t DEFAULT_MAX_TOTAL_CHANGES = 500000;

    explicit VoxelHistory(
        size_t maxEntries = DEFAULT_MAX_HISTORY,
        size_t maxTotalChanges = DEFAULT_MAX_TOTAL_CHANGES);

    void Clear();
    bool Execute(std::unique_ptr<IVoxelCommand> command, VoxelMap& map);
    bool Undo(VoxelMap& map);
    bool Redo(VoxelMap& map);

    bool CanUndo() const { return !m_undoStack.empty(); }
    bool CanRedo() const { return !m_redoStack.empty(); }
    size_t GetUndoCount() const { return m_undoStack.size(); }
    size_t GetRedoCount() const { return m_redoStack.size(); }

    std::string GetUndoLabel() const;
    std::string GetRedoLabel() const;

private:
    void TrimUndoStack();

    size_t m_maxEntries = DEFAULT_MAX_HISTORY;
    size_t m_maxTotalChanges = DEFAULT_MAX_TOTAL_CHANGES;
    size_t m_totalUndoChanges = 0;
    std::deque<std::unique_ptr<IVoxelCommand>> m_undoStack;
    std::vector<std::unique_ptr<IVoxelCommand>> m_redoStack;
};

} // namespace Core3D
