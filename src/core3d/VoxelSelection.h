#pragma once

#include "core3d/VoxelBounds.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelTypes.h"
#include <optional>
#include <unordered_set>
#include <vector>

namespace Core3D {

// Snapshot of selection state for Undo / Redo restoration.
struct VoxelSelectionSnapshot {
    std::vector<VoxelCoord> selectedCoords;
    std::optional<VoxelCoord> primaryCoord;
    std::optional<VoxelCoord> boxAnchorA;
    std::optional<VoxelCoord> boxAnchorB;

    bool operator==(const VoxelSelectionSnapshot&) const = default;
};

// Manages both multi-block selection and 3D box range selection for the 3D voxel editor.
class VoxelSelection {
public:
    void Clear();

    VoxelSelectionSnapshot CaptureSnapshot() const;
    void RestoreSnapshot(const VoxelSelectionSnapshot& snapshot);

    // Single / multi-block selection
    void SelectSingle(const VoxelCoord& coord);
    void ToggleBlock(const VoxelCoord& coord);
    void AddBlock(const VoxelCoord& coord);
    void RemoveBlock(const VoxelCoord& coord);

    // 3D box range selection (2-corner AABB)
    void BeginBox(const VoxelCoord& cornerA);
    void UpdateBox(const VoxelCoord& cornerB);
    void SetBox(const VoxelCoord& cornerA, const VoxelCoord& cornerB);
    void ClearBox();

    // Populate individual selection set with all existing blocks inside the current box.
    void CaptureBlocksInBox(const VoxelMap& map);

    // Prune coordinates that no longer exist in the map (e.g. after deletion or Undo).
    void PruneMissingBlocks(const VoxelMap& map);

    bool HasBox() const { return m_boxAnchorA.has_value(); }
    std::optional<VoxelCoord> GetBoxAnchorA() const { return m_boxAnchorA; }
    std::optional<VoxelBounds> GetBoxBounds() const;
    std::optional<VoxelBounds> GetSelectedBounds() const;
    std::optional<VoxelBounds> GetSelectedOccupiedBounds(const VoxelMap& map) const;

    bool IsEmpty() const { return m_selectedCoords.empty() && !m_boxAnchorA.has_value(); }
    bool HasSelectedBlocks() const { return !m_selectedCoords.empty(); }
    size_t GetSelectedBlockCount() const { return m_selectedCoords.size(); }
    uint64_t GetVersion() const noexcept { return m_version; }

    // Primary block coordinate used as camera orbit pivot or single-block fallback.
    std::optional<VoxelCoord> GetPrimaryCoord() const { return m_primaryCoord; }

    const std::unordered_set<VoxelCoord, VoxelCoordHash>& GetSelectedCoordSet() const { return m_selectedCoords; }

    // Collects all existing blocks covered by the selection (individual set, or box if set is empty).
    std::vector<VoxelBlock> CollectSelectedBlocks(const VoxelMap& map) const;

private:
    // Sorted list of individually selected coordinates.
    std::vector<VoxelCoord> GetSelectedCoords() const;
    // Side effect: updates m_primaryCoord to the first remaining selected coord (or nullopt).
    void RefreshPrimaryCoord();
    void InvalidateSelectionCache();

    std::unordered_set<VoxelCoord, VoxelCoordHash> m_selectedCoords;
    std::optional<VoxelCoord> m_primaryCoord;
    std::optional<VoxelCoord> m_boxAnchorA;
    std::optional<VoxelCoord> m_boxAnchorB;
    mutable bool m_boundsCacheDirty = true;
    mutable std::optional<VoxelBounds> m_cachedBounds;
    const VoxelMap* m_lastPrunedMap = nullptr;
    std::optional<uint64_t> m_lastPrunedMapVersion;
    uint64_t m_version = 1;
};

} // namespace Core3D
