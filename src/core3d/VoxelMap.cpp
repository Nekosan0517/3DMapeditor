#include "core3d/VoxelMap.h"

#include "core3d/VoxelBounds.h"
#include <algorithm>
#include <bit>
#include <optional>

namespace Core3D {

namespace {

constexpr int FloorDiv16(int v) noexcept {
    return (v >= 0) ? (v >> 4) : -(((-v) + 15) >> 4);
}

constexpr int FloorMod16(int v) noexcept {
    return v - (FloorDiv16(v) << 4);
}

} // namespace

void VoxelMap::Clear() {
    m_blocks.clear();
    m_chunks.clear();
    m_dirtyChunks.clear();
    ++m_mutationVersion;
    ++m_resetVersion;
}

void VoxelMap::Reserve(size_t expectedBlockCount) {
    m_blocks.reserve(expectedBlockCount);
    if (expectedBlockCount > 0) {
        m_chunks.reserve((expectedBlockCount / 64) + 1);
    }
}

void VoxelMap::SetBlock(const VoxelBlock& block) {
    auto it = m_blocks.find(block.coord);
    if (it != m_blocks.end()) {
        if (it->second == block) {
            return;
        }
        it->second = block;
    }
    else {
        m_blocks.emplace(block.coord, block);
    }
    const VoxelChunkCoord cc = ToChunkCoord(block.coord);
    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(block.coord, lx, ly, lz);
    m_chunks[cc].Set(lx, ly, lz);
    MarkChunkDirty(cc, lx, ly, lz, true);
    ++m_mutationVersion;
}

void VoxelMap::SetBlock(VoxelBlock&& block) {
    const VoxelCoord coord = block.coord;
    auto it = m_blocks.find(coord);
    if (it != m_blocks.end()) {
        if (it->second == block) {
            return;
        }
        it->second = std::move(block);
    }
    else {
        m_blocks.emplace(coord, std::move(block));
    }
    const VoxelChunkCoord cc = ToChunkCoord(coord);
    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(coord, lx, ly, lz);
    m_chunks[cc].Set(lx, ly, lz);
    MarkChunkDirty(cc, lx, ly, lz, true);
    ++m_mutationVersion;
}

void VoxelMap::LoadBlockBulk(VoxelBlock&& block) {
    const VoxelCoord coord = block.coord;
    m_blocks.insert_or_assign(coord, std::move(block));
    const VoxelChunkCoord cc = ToChunkCoord(coord);
    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(coord, lx, ly, lz);
    m_chunks[cc].Set(lx, ly, lz);
}

void VoxelMap::FinishBulkLoad() {
    m_dirtyChunks.clear();
    ++m_mutationVersion;
    ++m_resetVersion;
}

bool VoxelMap::RemoveBlock(const VoxelCoord& coord) {
    auto it = m_blocks.find(coord);
    if (it == m_blocks.end()) {
        return false;
    }
    m_blocks.erase(it);

    const VoxelChunkCoord cc = ToChunkCoord(coord);
    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(coord, lx, ly, lz);
    auto chunkIt = m_chunks.find(cc);
    if (chunkIt != m_chunks.end()) {
        chunkIt->second.Clear(lx, ly, lz);
        if (chunkIt->second.count == 0) {
            m_chunks.erase(chunkIt);
        }
    }

    MarkChunkDirty(cc, lx, ly, lz, true);
    ++m_mutationVersion;
    return true;
}

std::optional<VoxelBlock> VoxelMap::GetBlock(const VoxelCoord& coord) const {
    if (const VoxelBlock* found = FindBlock(coord)) {
        return *found;
    }
    return std::nullopt;
}

const VoxelBlock* VoxelMap::FindBlock(const VoxelCoord& coord) const {
    auto it = m_blocks.find(coord);
    if (it == m_blocks.end()) {
        return nullptr;
    }
    return &it->second;
}

bool VoxelMap::HasBlock(const VoxelCoord& coord) const {
    const VoxelChunkCoord cc = ToChunkCoord(coord);
    auto it = m_chunks.find(cc);
    if (it == m_chunks.end()) {
        return false;
    }
    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(coord, lx, ly, lz);
    return it->second.Test(lx, ly, lz);
}

const VoxelChunkOccupancy* VoxelMap::FindChunkOccupancy(const VoxelChunkCoord& chunk) const {
    auto it = m_chunks.find(chunk);
    if (it == m_chunks.end()) {
        return nullptr;
    }
    return &it->second;
}

bool VoxelMap::TryGetCoordBounds(VoxelCoord& outMin, VoxelCoord& outMax) const {
    std::optional<VoxelBounds> chunkBounds;
    for (const auto& [cc, occ] : m_chunks) {
        if (occ.count == 0) {
            continue;
        }
        const VoxelCoord c{ cc.cx, cc.cy, cc.cz };
        if (!chunkBounds) {
            chunkBounds = VoxelBounds{ c, c };
        }
        else {
            chunkBounds->Expand(c);
        }
    }

    if (!chunkBounds) {
        return false;
    }

    outMin = VoxelCoord{
        chunkBounds->min.x * CHUNK_SIZE,
        chunkBounds->min.y * CHUNK_SIZE,
        chunkBounds->min.z * CHUNK_SIZE
    };
    outMax = VoxelCoord{
        (chunkBounds->max.x + 1) * CHUNK_SIZE - 1,
        (chunkBounds->max.y + 1) * CHUNK_SIZE - 1,
        (chunkBounds->max.z + 1) * CHUNK_SIZE - 1
    };
    return true;
}

std::vector<VoxelCoord> VoxelMap::GetAllCoords() const {
    std::vector<VoxelCoord> result;
    result.reserve(m_blocks.size());
    for (const auto& [coord, block] : m_blocks) {
        result.push_back(coord);
    }
    return result;
}

std::vector<VoxelCoord> VoxelMap::GetCoordsInBounds(const VoxelBounds& bounds) const {
    std::vector<VoxelCoord> result;
    if (m_blocks.empty() || bounds.min.x > bounds.max.x || bounds.min.y > bounds.max.y || bounds.min.z > bounds.max.z) {
        return result;
    }

    const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
    const auto emitChunk = [&](const VoxelChunkCoord& cc, const VoxelChunkOccupancy& occ) {
        if (occ.count == 0) { return; }
        const int baseX = cc.cx * CHUNK_SIZE, baseY = cc.cy * CHUNK_SIZE, baseZ = cc.cz * CHUNK_SIZE;
        const int x0 = (std::max)(0, bounds.min.x - baseX), x1 = (std::min)(CHUNK_SIZE - 1, bounds.max.x - baseX);
        const int y0 = (std::max)(0, bounds.min.y - baseY), y1 = (std::min)(CHUNK_SIZE - 1, bounds.max.y - baseY);
        const int z0 = (std::max)(0, bounds.min.z - baseZ), z1 = (std::min)(CHUNK_SIZE - 1, bounds.max.z - baseZ);
        if (x0 > x1 || y0 > y1 || z0 > z1) { return; }

        if (static_cast<uint32_t>((x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1)) <= occ.count) {
            for (int ly = y0; ly <= y1; ++ly)
                for (int lz = z0; lz <= z1; ++lz)
                    for (int lx = x0; lx <= x1; ++lx)
                        if (occ.Test(lx, ly, lz)) { result.push_back({ baseX + lx, baseY + ly, baseZ + lz }); }
            return;
        }
        for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
            for (uint64_t word = occ.bits[w]; word != 0; word &= (word - 1)) {
                const int idx = (static_cast<int>(w) << 6) | std::countr_zero(word);
                const int lx = idx & 15, lz = (idx >> 4) & 15, ly = (idx >> 8) & 15;
                if (lx >= x0 && lx <= x1 && ly >= y0 && ly <= y1 && lz >= z0 && lz <= z1) {
                    result.push_back({ baseX + lx, baseY + ly, baseZ + lz });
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
                    if (const auto* occ = FindChunkOccupancy({ cx, cy, cz })) { emitChunk({ cx, cy, cz }, *occ); }
    }
    else {
        for (const auto& [cc, occ] : m_chunks) {
            if (cc.cx >= minC.cx && cc.cx <= maxC.cx && cc.cy >= minC.cy && cc.cy <= maxC.cy &&
                cc.cz >= minC.cz && cc.cz <= maxC.cz) {
                emitChunk(cc, occ);
            }
        }
    }
    return result;
}

void VoxelMap::SetVoxelSize(float size) {
    if (size > 0.0f && size != m_voxelSize) {
        m_voxelSize = size;
        ++m_mutationVersion;
        ++m_resetVersion;
    }
}

VoxelChunkCoord VoxelMap::ToChunkCoord(const VoxelCoord& coord) noexcept {
    return VoxelChunkCoord{
        FloorDiv16(coord.x),
        FloorDiv16(coord.y),
        FloorDiv16(coord.z)
    };
}

void VoxelMap::ToLocalCoord(const VoxelCoord& coord, int& outLx, int& outLy, int& outLz) noexcept {
    outLx = FloorMod16(coord.x);
    outLy = FloorMod16(coord.y);
    outLz = FloorMod16(coord.z);
}

VoxelMap::DirtyChunkSet VoxelMap::ConsumeDirtyChunks() {
    DirtyChunkSet out;
    out.swap(m_dirtyChunks);
    return out;
}

void VoxelMap::MarkChunkDirty(
    const VoxelChunkCoord& cc, int lx, int ly, int lz, bool includeBoundaryNeighbors) {

    m_dirtyChunks.insert(cc);
    if (!includeBoundaryNeighbors) {
        return;
    }

    if (lx == 0) m_dirtyChunks.insert({ cc.cx - 1, cc.cy, cc.cz });
    if (lx == CHUNK_SIZE - 1) m_dirtyChunks.insert({ cc.cx + 1, cc.cy, cc.cz });
    if (ly == 0) m_dirtyChunks.insert({ cc.cx, cc.cy - 1, cc.cz });
    if (ly == CHUNK_SIZE - 1) m_dirtyChunks.insert({ cc.cx, cc.cy + 1, cc.cz });
    if (lz == 0) m_dirtyChunks.insert({ cc.cx, cc.cy, cc.cz - 1 });
    if (lz == CHUNK_SIZE - 1) m_dirtyChunks.insert({ cc.cx, cc.cy, cc.cz + 1 });
}

} // namespace Core3D
