#include "core3d/VoxelSelection.h"

#include <algorithm>

namespace Core3D {

VoxelBounds VoxelBounds::FromCorners(const VoxelCoord& a, const VoxelCoord& b) {
    VoxelBounds bounds;
    bounds.min = {
        (std::min)(a.x, b.x),
        (std::min)(a.y, b.y),
        (std::min)(a.z, b.z)
    };
    bounds.max = {
        (std::max)(a.x, b.x),
        (std::max)(a.y, b.y),
        (std::max)(a.z, b.z)
    };
    return bounds;
}

bool VoxelBounds::Contains(const VoxelCoord& c) const {
    return c.x >= min.x && c.x <= max.x &&
           c.y >= min.y && c.y <= max.y &&
           c.z >= min.z && c.z <= max.z;
}

VoxelCoord VoxelBounds::GetSize() const {
    return {
        max.x - min.x + 1,
        max.y - min.y + 1,
        max.z - min.z + 1
    };
}

size_t VoxelBounds::GetVolume() const {
    VoxelCoord sz = GetSize();
    if (sz.x <= 0 || sz.y <= 0 || sz.z <= 0) {
        return 0;
    }
    return static_cast<size_t>(sz.x) * static_cast<size_t>(sz.y) * static_cast<size_t>(sz.z);
}

VoxelBounds VoxelBounds::Translated(const VoxelCoord& delta) const {
    return VoxelBounds{ min + delta, max + delta };
}

VECTOR VoxelBounds::GetWorldCenter(float voxelSize) const {
    return VGet(
        static_cast<float>(min.x + max.x) * 0.5f * voxelSize,
        static_cast<float>(min.y + max.y) * 0.5f * voxelSize,
        static_cast<float>(min.z + max.z) * 0.5f * voxelSize);
}

void VoxelSelection::RefreshPrimaryCoord() {
    m_primaryCoord = m_selectedCoords.empty()
        ? std::nullopt
        : std::optional<VoxelCoord>(*m_selectedCoords.begin());
}

void VoxelSelection::Clear() {
    m_selectedCoords.clear();
    m_primaryCoord.reset();
    m_boxAnchorA.reset();
    m_boxAnchorB.reset();
}

void VoxelSelection::SelectSingle(const VoxelCoord& coord) {
    m_selectedCoords.clear();
    m_boxAnchorA.reset();
    m_boxAnchorB.reset();
    m_selectedCoords.insert(coord);
    m_primaryCoord = coord;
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
}

void VoxelSelection::AddBlock(const VoxelCoord& coord) {
    m_selectedCoords.insert(coord);
    m_primaryCoord = coord;
}

void VoxelSelection::RemoveBlock(const VoxelCoord& coord) {
    m_selectedCoords.erase(coord);
    if (m_primaryCoord && *m_primaryCoord == coord) {
        RefreshPrimaryCoord();
    }
}

void VoxelSelection::BeginBox(const VoxelCoord& cornerA) {
    m_boxAnchorA = cornerA;
    m_boxAnchorB = cornerA;
}

void VoxelSelection::UpdateBox(const VoxelCoord& cornerB) {
    if (!m_boxAnchorA) {
        m_boxAnchorA = cornerB;
    }
    m_boxAnchorB = cornerB;
}

void VoxelSelection::SetBox(const VoxelCoord& cornerA, const VoxelCoord& cornerB) {
    m_boxAnchorA = cornerA;
    m_boxAnchorB = cornerB;
}

void VoxelSelection::ClearBox() {
    m_boxAnchorA.reset();
    m_boxAnchorB.reset();
}

void VoxelSelection::CaptureBlocksInBox(const VoxelMap& map) {
    auto bounds = GetBoxBounds();
    if (!bounds) {
        return;
    }
    m_selectedCoords.clear();
    m_primaryCoord.reset();

    for (const auto& block : map.GetAllBlocks()) {
        if (bounds->Contains(block.coord)) {
            m_selectedCoords.insert(block.coord);
            if (!m_primaryCoord) {
                m_primaryCoord = block.coord;
            }
        }
    }
}

void VoxelSelection::PruneMissingBlocks(const VoxelMap& map) {
    for (auto it = m_selectedCoords.begin(); it != m_selectedCoords.end(); ) {
        if (!map.HasBlock(*it)) {
            it = m_selectedCoords.erase(it);
        }
        else {
            ++it;
        }
    }
    if (m_primaryCoord && !map.HasBlock(*m_primaryCoord)) {
        RefreshPrimaryCoord();
    }
}

std::optional<VoxelBounds> VoxelSelection::GetBoxBounds() const {
    if (!m_boxAnchorA) {
        return std::nullopt;
    }
    VoxelCoord b = m_boxAnchorB ? *m_boxAnchorB : *m_boxAnchorA;
    return VoxelBounds::FromCorners(*m_boxAnchorA, b);
}

std::optional<VoxelBounds> VoxelSelection::GetSelectedBounds() const {
    if (m_selectedCoords.empty()) {
        return std::nullopt;
    }
    auto it = m_selectedCoords.begin();
    VoxelCoord minC = *it;
    VoxelCoord maxC = *it;
    for (++it; it != m_selectedCoords.end(); ++it) {
        minC.x = (std::min)(minC.x, it->x);
        minC.y = (std::min)(minC.y, it->y);
        minC.z = (std::min)(minC.z, it->z);
        maxC.x = (std::max)(maxC.x, it->x);
        maxC.y = (std::max)(maxC.y, it->y);
        maxC.z = (std::max)(maxC.z, it->z);
    }
    return VoxelBounds{ minC, maxC };
}

bool VoxelSelection::IsSelected(const VoxelCoord& coord) const {
    return m_selectedCoords.find(coord) != m_selectedCoords.end();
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
            if (auto blk = map.GetBlock(coord)) {
                result.push_back(*blk);
            }
        }
        return result;
    }

    if (auto bounds = GetBoxBounds()) {
        for (const auto& block : map.GetAllBlocks()) {
            if (bounds->Contains(block.coord)) {
                result.push_back(block);
            }
        }
        std::sort(result.begin(), result.end(), [](const VoxelBlock& a, const VoxelBlock& b) {
            return a.coord < b.coord;
        });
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
    for (const auto& coord : snapshot.selectedCoords) {
        m_selectedCoords.insert(coord);
    }
    m_primaryCoord = snapshot.primaryCoord;
    m_boxAnchorA = snapshot.boxAnchorA;
    m_boxAnchorB = snapshot.boxAnchorB;
}

} // namespace Core3D
