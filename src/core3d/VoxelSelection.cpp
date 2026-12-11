#include "core3d/VoxelSelection.h"

#include "core3d/VoxelFootprint.h"
#include <algorithm>

namespace Core3D {

void VoxelSelection::RefreshPrimaryCoord() {
    m_primaryCoord = m_selectedCoords.empty()
        ? std::nullopt
        : std::optional<VoxelCoord>(*m_selectedCoords.begin());
}

void VoxelSelection::InvalidateSelectionCache() {
    m_boundsCacheDirty = true;
    m_cachedBounds.reset();
    m_lastPrunedMap = nullptr;
    m_lastPrunedMapVersion.reset();
    ++m_version;
}

void VoxelSelection::Clear() {
    m_selectedCoords.clear();
    m_primaryCoord.reset();
    m_boxAnchorA.reset();
    m_boxAnchorB.reset();
    InvalidateSelectionCache();
}

void VoxelSelection::SelectSingle(const VoxelCoord& coord) {
    m_selectedCoords.clear();
    m_boxAnchorA.reset();
    m_boxAnchorB.reset();
    m_selectedCoords.insert(coord);
    m_primaryCoord = coord;
    InvalidateSelectionCache();
}

void VoxelSelection::ToggleBlock(const VoxelCoord& coord) {
    auto it = m_selectedCoords.find(coord);
    if (it != m_selectedCoords.end()) {
        m_selectedCoords.erase(it);
        if (m_primaryCoord && *m_primaryCoord == coord) {
            RefreshPrimaryCoord();
        }
    }
    else {
        m_selectedCoords.insert(coord);
        m_primaryCoord = coord;
    }
    InvalidateSelectionCache();
}

void VoxelSelection::AddBlock(const VoxelCoord& coord) {
    m_selectedCoords.insert(coord);
    m_primaryCoord = coord;
    InvalidateSelectionCache();
}

void VoxelSelection::RemoveBlock(const VoxelCoord& coord) {
    if (m_selectedCoords.erase(coord) > 0) {
        InvalidateSelectionCache();
    }
    if (m_primaryCoord && *m_primaryCoord == coord) {
        RefreshPrimaryCoord();
    }
}

void VoxelSelection::BeginBox(const VoxelCoord& cornerA) {
    m_boxAnchorA = cornerA;
    m_boxAnchorB = cornerA;
    ++m_version;
}

void VoxelSelection::UpdateBox(const VoxelCoord& cornerB) {
    if (!m_boxAnchorA) {
        m_boxAnchorA = cornerB;
    }
    m_boxAnchorB = cornerB;
    ++m_version;
}

void VoxelSelection::SetBox(const VoxelCoord& cornerA, const VoxelCoord& cornerB) {
    m_boxAnchorA = cornerA;
    m_boxAnchorB = cornerB;
    ++m_version;
}

void VoxelSelection::ClearBox() {
    if (m_boxAnchorA.has_value() || m_boxAnchorB.has_value()) {
        m_boxAnchorA.reset();
        m_boxAnchorB.reset();
        ++m_version;
    }
}

void VoxelSelection::CaptureBlocksInBox(const VoxelMap& map) {
    auto bounds = GetBoxBounds();
    if (!bounds) {
        return;
    }
    m_selectedCoords.clear();
    m_primaryCoord.reset();

    const auto coords = map.GetAnchorsInBounds(*bounds);
    m_selectedCoords.reserve(coords.size());
    for (const auto& coord : coords) {
        m_selectedCoords.insert(coord);
        if (!m_primaryCoord) {
            m_primaryCoord = coord;
        }
    }
    m_boundsCacheDirty = true;
    m_cachedBounds.reset();
    m_lastPrunedMap = &map;
    m_lastPrunedMapVersion = map.GetMutationVersion();
    ++m_version;
}

void VoxelSelection::PruneMissingBlocks(const VoxelMap& map) {
    const uint64_t mapVer = map.GetMutationVersion();
    if (m_lastPrunedMap == &map && m_lastPrunedMapVersion == mapVer) {
        return;
    }

    bool removedAny = false;
    for (auto it = m_selectedCoords.begin(); it != m_selectedCoords.end(); ) {
        if (!map.FindBlock(*it)) {
            it = m_selectedCoords.erase(it);
            removedAny = true;
        }
        else {
            ++it;
        }
    }
    if (removedAny) {
        m_boundsCacheDirty = true;
        m_cachedBounds.reset();
        ++m_version;
    }
    if (m_primaryCoord && !map.FindBlock(*m_primaryCoord)) {
        RefreshPrimaryCoord();
    }
    m_lastPrunedMap = &map;
    m_lastPrunedMapVersion = mapVer;
}

std::optional<VoxelBounds> VoxelSelection::GetBoxBounds() const {
    if (!m_boxAnchorA) {
        return std::nullopt;
    }
    VoxelCoord b = m_boxAnchorB ? *m_boxAnchorB : *m_boxAnchorA;
    return VoxelBounds::FromCorners(*m_boxAnchorA, b);
}

std::optional<VoxelBounds> VoxelSelection::GetSelectedBounds() const {
    if (!m_boundsCacheDirty) {
        return m_cachedBounds;
    }
    m_boundsCacheDirty = false;
    if (m_selectedCoords.empty()) {
        m_cachedBounds.reset();
        return m_cachedBounds;
    }
    auto it = m_selectedCoords.begin();
    VoxelBounds bounds{ *it, *it };
    for (++it; it != m_selectedCoords.end(); ++it) {
        bounds.Expand(*it);
    }
    m_cachedBounds = bounds;
    return m_cachedBounds;
}

std::optional<VoxelBounds> VoxelSelection::GetSelectedOccupiedBounds(const VoxelMap& map) const {
    if (m_selectedCoords.empty()) {
        return std::nullopt;
    }
    std::optional<VoxelBounds> bounds;
    for (const auto& coord : m_selectedCoords) {
        const VoxelBlock* blk = map.FindBlock(coord);
        const VoxelBounds b = blk ? GetBlockOccupiedBounds(*blk) : VoxelBounds{ coord, coord };
        if (!bounds) {
            bounds = b;
        }
        else {
            bounds->Expand(b);
        }
    }
    return bounds;
}

std::vector<VoxelCoord> VoxelSelection::GetSelectedCoords() const {
    std::vector<VoxelCoord> coords(m_selectedCoords.begin(), m_selectedCoords.end());
    std::sort(coords.begin(), coords.end());
    return coords;
}

std::vector<VoxelBlock> VoxelSelection::CollectSelectedBlocks(const VoxelMap& map) const {
    std::vector<VoxelBlock> result;

    if (!m_selectedCoords.empty()) {
        result.reserve(m_selectedCoords.size());
        for (const auto& coord : GetSelectedCoords()) {
            if (const VoxelBlock* blk = map.FindBlock(coord)) {
                result.push_back(*blk);
            }
        }
        return result;
    }

    if (auto bounds = GetBoxBounds()) {
        auto coords = map.GetAnchorsInBounds(*bounds);
        std::sort(coords.begin(), coords.end());
        result.reserve(coords.size());
        for (const auto& coord : coords) {
            if (const VoxelBlock* blk = map.FindBlock(coord)) {
                result.push_back(*blk);
            }
        }
    }

    return result;
}

VoxelSelectionSnapshot VoxelSelection::CaptureSnapshot() const {
    VoxelSelectionSnapshot snap;
    snap.selectedCoords = GetSelectedCoords();
    snap.primaryCoord = m_primaryCoord;
    snap.boxAnchorA = m_boxAnchorA;
    snap.boxAnchorB = m_boxAnchorB;
    return snap;
}

void VoxelSelection::RestoreSnapshot(const VoxelSelectionSnapshot& snapshot) {
    m_selectedCoords.clear();
    m_selectedCoords.reserve(snapshot.selectedCoords.size());
    for (const auto& coord : snapshot.selectedCoords) {
        m_selectedCoords.insert(coord);
    }
    m_primaryCoord = snapshot.primaryCoord;
    m_boxAnchorA = snapshot.boxAnchorA;
    m_boxAnchorB = snapshot.boxAnchorB;
    InvalidateSelectionCache();
}

} // namespace Core3D
