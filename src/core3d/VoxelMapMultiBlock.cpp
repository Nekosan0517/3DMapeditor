#include "core3d/VoxelMap.h"

#include "core3d/VoxelFootprint.h"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <unordered_set>

namespace Core3D {

namespace {

bool ChunkIntersectsBoxMinusIgnore(
    const VoxelChunkOccupancy& occ,
    const VoxelChunkLocalBox& queryBox,
    const VoxelChunkLocalBox* ignoreBox) noexcept {

    if (!ignoreBox) {
        return occ.IntersectsBox(queryBox.x0, queryBox.y0, queryBox.z0, queryBox.x1, queryBox.y1, queryBox.z1);
    }

    uint64_t qMasks[4];
    VoxelChunkOccupancy::BuildZGroupMasks(queryBox.x0, queryBox.z0, queryBox.x1, queryBox.z1, qMasks);
    uint64_t igMasks[4];
    VoxelChunkOccupancy::BuildZGroupMasks(ignoreBox->x0, ignoreBox->z0, ignoreBox->x1, ignoreBox->z1, igMasks);

    const int g0 = queryBox.z0 >> 2;
    const int g1 = queryBox.z1 >> 2;
    for (int ly = queryBox.y0; ly <= queryBox.y1; ++ly) {
        const bool yIgnored = (ly >= ignoreBox->y0 && ly <= ignoreBox->y1);
        const size_t baseW = static_cast<size_t>(ly) << 2;
        for (int g = g0; g <= g1; ++g) {
            const uint64_t mask = yIgnored ? (qMasks[g] & ~igMasks[g]) : qMasks[g];
            if (mask != 0 && (occ.bits[baseW + static_cast<size_t>(g)] & mask) != 0) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

void VoxelMap::RegisterBlockOccupancy(
    const VoxelBounds& bounds, const VoxelCoord& anchor, bool isMultiBlock) {

    const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
    for (int cy = minC.cy; cy <= maxC.cy; ++cy) {
        for (int cz = minC.cz; cz <= maxC.cz; ++cz) {
            for (int cx = minC.cx; cx <= maxC.cx; ++cx) {
                const VoxelChunkCoord cc{ cx, cy, cz };
                VoxelChunkLocalBox box;
                if (!VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, box)) {
                    continue;
                }
                m_chunks[cc].SetBox(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1);
                if (isMultiBlock) {
                    m_chunkMultiBlocks[cc].push_back(MultiBlockOccupancyRef{ anchor, bounds });
                }
            }
        }
    }
}

void VoxelMap::UnregisterBlockOccupancy(
    const VoxelBounds& bounds, const VoxelCoord& anchor, bool isMultiBlock) {

    const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
    for (int cy = minC.cy; cy <= maxC.cy; ++cy) {
        for (int cz = minC.cz; cz <= maxC.cz; ++cz) {
            for (int cx = minC.cx; cx <= maxC.cx; ++cx) {
                const VoxelChunkCoord cc{ cx, cy, cz };
                VoxelChunkLocalBox box;
                if (!VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, box)) {
                    continue;
                }
                if (auto occIt = m_chunks.find(cc); occIt != m_chunks.end()) {
                    occIt->second.ClearBox(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1);
                    if (occIt->second.count == 0) {
                        m_chunks.erase(occIt);
                    }
                }
                if (isMultiBlock) {
                    if (auto mbIt = m_chunkMultiBlocks.find(cc); mbIt != m_chunkMultiBlocks.end()) {
                        auto& list = mbIt->second;
                        for (size_t i = 0; i < list.size(); ++i) {
                            if (list[i].anchor == anchor) {
                                list[i] = list.back();
                                list.pop_back();
                                break;
                            }
                        }
                        if (list.empty()) {
                            m_chunkMultiBlocks.erase(mbIt);
                        }
                    }
                }
            }
        }
    }
}

void VoxelMap::MarkBoundsDirty(const VoxelBounds& bounds, bool includeBoundaryNeighbors) {
    const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
    for (int cy = minC.cy; cy <= maxC.cy; ++cy)
        for (int cz = minC.cz; cz <= maxC.cz; ++cz)
            for (int cx = minC.cx; cx <= maxC.cx; ++cx)
                m_dirtyChunks.insert({ cx, cy, cz });

    if (!includeBoundaryNeighbors) {
        return;
    }

    int minLx = 0, minLy = 0, minLz = 0;
    int maxLx = 0, maxLy = 0, maxLz = 0;
    ToLocalCoord(bounds.min, minLx, minLy, minLz);
    ToLocalCoord(bounds.max, maxLx, maxLy, maxLz);

    if (minLx == 0)
        for (int cy = minC.cy; cy <= maxC.cy; ++cy)
            for (int cz = minC.cz; cz <= maxC.cz; ++cz)
                m_dirtyChunks.insert({ minC.cx - 1, cy, cz });
    if (maxLx == CHUNK_SIZE - 1)
        for (int cy = minC.cy; cy <= maxC.cy; ++cy)
            for (int cz = minC.cz; cz <= maxC.cz; ++cz)
                m_dirtyChunks.insert({ maxC.cx + 1, cy, cz });
    if (minLy == 0)
        for (int cz = minC.cz; cz <= maxC.cz; ++cz)
            for (int cx = minC.cx; cx <= maxC.cx; ++cx)
                m_dirtyChunks.insert({ cx, minC.cy - 1, cz });
    if (maxLy == CHUNK_SIZE - 1)
        for (int cz = minC.cz; cz <= maxC.cz; ++cz)
            for (int cx = minC.cx; cx <= maxC.cx; ++cx)
                m_dirtyChunks.insert({ cx, maxC.cy + 1, cz });
    if (minLz == 0)
        for (int cy = minC.cy; cy <= maxC.cy; ++cy)
            for (int cx = minC.cx; cx <= maxC.cx; ++cx)
                m_dirtyChunks.insert({ cx, cy, minC.cz - 1 });
    if (maxLz == CHUNK_SIZE - 1)
        for (int cy = minC.cy; cy <= maxC.cy; ++cy)
            for (int cx = minC.cx; cx <= maxC.cx; ++cx)
                m_dirtyChunks.insert({ cx, cy, maxC.cz + 1 });
}

std::optional<VoxelCoord> VoxelMap::ResolveAnchor(const VoxelCoord& coord) const {
    if (m_blocks.find(coord) != m_blocks.end()) {
        return coord;
    }
    if (const auto* list = FindChunkMultiBlocks(ToChunkCoord(coord))) {
        for (const auto& entry : *list) {
            if (entry.bounds.Contains(coord)) {
                return entry.anchor;
            }
        }
    }
    return std::nullopt;
}

const VoxelBlock* VoxelMap::FindOccupyingBlock(const VoxelCoord& coord) const {
    if (const VoxelBlock* direct = FindBlock(coord)) {
        return direct;
    }
    if (const auto* list = FindChunkMultiBlocks(ToChunkCoord(coord))) {
        for (const auto& entry : *list) {
            if (entry.bounds.Contains(coord)) {
                return FindBlock(entry.anchor);
            }
        }
    }
    return nullptr;
}

bool VoxelMap::HasOverlap(
    const VoxelBounds& bounds,
    const std::optional<VoxelCoord>& ignoreAnchor) const {

    if (m_chunks.empty() || bounds.min.x > bounds.max.x || bounds.min.y > bounds.max.y || bounds.min.z > bounds.max.z) {
        return false;
    }

    std::optional<VoxelBounds> ignoreBounds;
    if (ignoreAnchor) {
        if (const VoxelBlock* ignored = FindBlock(*ignoreAnchor)) {
            const VoxelBounds b = GetBlockOccupiedBounds(*ignored);
            if (bounds.Intersects(b)) {
                ignoreBounds = b;
            }
        }
    }

    const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
    for (int cy = minC.cy; cy <= maxC.cy; ++cy) {
        for (int cz = minC.cz; cz <= maxC.cz; ++cz) {
            for (int cx = minC.cx; cx <= maxC.cx; ++cx) {
                const VoxelChunkCoord cc{ cx, cy, cz };
                const VoxelChunkOccupancy* occ = FindChunkOccupancy(cc);
                if (!occ || occ->count == 0) {
                    continue;
                }
                VoxelChunkLocalBox queryBox;
                if (!VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, queryBox)) {
                    continue;
                }
                VoxelChunkLocalBox igBox;
                const VoxelChunkLocalBox* igPtr = nullptr;
                if (ignoreBounds && VoxelChunkLocalBox::TryFromWorldBounds(cc, *ignoreBounds, igBox)) {
                    igPtr = &igBox;
                }
                if (ChunkIntersectsBoxMinusIgnore(*occ, queryBox, igPtr)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool VoxelMap::CanPlaceBlock(
    const VoxelBlock& block,
    const std::optional<VoxelCoord>& ignoreAnchor) const {

    VoxelBounds bounds;
    if (!TryComputeOccupiedBounds(block.coord, block.footprint, block.facing, block.quarterTurn, bounds)) {
        return false;
    }
    return !HasOverlap(bounds, ignoreAnchor);
}

std::vector<VoxelCoord> VoxelMap::GetAnchorsInBounds(const VoxelBounds& bounds) const {
    std::vector<VoxelCoord> result;
    if (m_blocks.empty() || bounds.min.x > bounds.max.x || bounds.min.y > bounds.max.y || bounds.min.z > bounds.max.z) {
        return result;
    }

    std::unordered_set<VoxelCoord, VoxelCoordHash> seen;
    const auto addAnchor = [&](const VoxelCoord& anchor) {
        if (seen.insert(anchor).second) {
            result.push_back(anchor);
        }
    };

    const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
    const auto visitChunk = [&](const VoxelChunkCoord& cc, const VoxelChunkOccupancy& occ) {
        if (occ.count == 0) return;
        VoxelChunkLocalBox box;
        if (!VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, box)) return;

        const int baseX = cc.cx * CHUNK_SIZE, baseY = cc.cy * CHUNK_SIZE, baseZ = cc.cz * CHUNK_SIZE;
        if (static_cast<uint32_t>((box.x1 - box.x0 + 1) * (box.y1 - box.y0 + 1) * (box.z1 - box.z0 + 1)) <= occ.count) {
            for (int ly = box.y0; ly <= box.y1; ++ly)
                for (int lz = box.z0; lz <= box.z1; ++lz)
                    for (int lx = box.x0; lx <= box.x1; ++lx) {
                        if (!occ.Test(lx, ly, lz)) continue;
                        const VoxelCoord c{ baseX + lx, baseY + ly, baseZ + lz };
                        if (FindBlock(c)) addAnchor(c);
                    }
        }
        else {
            for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
                for (uint64_t word = occ.bits[w]; word != 0; word &= (word - 1)) {
                    const int idx = (static_cast<int>(w) << 6) | std::countr_zero(word);
                    const int lx = idx & 15, lz = (idx >> 4) & 15, ly = (idx >> 8) & 15;
                    if (lx >= box.x0 && lx <= box.x1 && ly >= box.y0 && ly <= box.y1 && lz >= box.z0 && lz <= box.z1) {
                        const VoxelCoord c{ baseX + lx, baseY + ly, baseZ + lz };
                        if (FindBlock(c)) addAnchor(c);
                    }
                }
            }
        }
        if (const auto* mbList = FindChunkMultiBlocks(cc)) {
            for (const auto& entry : *mbList) {
                if (entry.bounds.Intersects(bounds)) {
                    addAnchor(entry.anchor);
                }
            }
        }
    };

    const uint64_t sx = static_cast<uint64_t>(static_cast<int64_t>(maxC.cx) - minC.cx + 1);
    const uint64_t sy = static_cast<uint64_t>(static_cast<int64_t>(maxC.cy) - minC.cy + 1);
    const uint64_t sz = static_cast<uint64_t>(static_cast<int64_t>(maxC.cz) - minC.cz + 1);
    const uint64_t cap = m_chunks.size();
    const bool iterateGrid = (sx <= cap && sy <= cap && sz <= cap && sx * sy <= cap && sx * sy * sz <= cap);
    if (iterateGrid) {
        for (int cy = minC.cy; cy <= maxC.cy; ++cy)
            for (int cz = minC.cz; cz <= maxC.cz; ++cz)
                for (int cx = minC.cx; cx <= maxC.cx; ++cx)
                    if (const auto* occ = FindChunkOccupancy({ cx, cy, cz })) { visitChunk({ cx, cy, cz }, *occ); }
    }
    else {
        for (const auto& [cc, occ] : m_chunks) {
            if (cc.cx >= minC.cx && cc.cx <= maxC.cx && cc.cy >= minC.cy && cc.cy <= maxC.cy &&
                cc.cz >= minC.cz && cc.cz <= maxC.cz) {
                visitChunk(cc, occ);
            }
        }
    }
    return result;
}

} // namespace Core3D

