#include "core3d/VoxelMap.h"

#include <algorithm>
#include <limits>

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

void VoxelMap::SetBlock(const VoxelBlock& block) {
    m_blocks[block.coord] = block;
    const VoxelChunkCoord cc = ToChunkCoord(block.coord);
    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(block.coord, lx, ly, lz);
    m_chunks[cc].Set(lx, ly, lz);
    MarkChunkDirty(block.coord, true);
    ++m_mutationVersion;
}

bool VoxelMap::RemoveBlock(const VoxelCoord& coord) {
    auto it = m_blocks.find(coord);
    if (it == m_blocks.end()) {
        return false;
    }
    m_blocks.erase(it);

    const VoxelChunkCoord cc = ToChunkCoord(coord);
    auto chunkIt = m_chunks.find(cc);
    if (chunkIt != m_chunks.end()) {
        int lx = 0, ly = 0, lz = 0;
        ToLocalCoord(coord, lx, ly, lz);
        chunkIt->second.Clear(lx, ly, lz);
        if (chunkIt->second.count == 0) {
            m_chunks.erase(chunkIt);
        }
    }

    MarkChunkDirty(coord, true);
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

bool VoxelMap::SetBlockFacing(const VoxelCoord& coord, BlockFacing facing) {
    return ModifyBlockOrientation(coord, [facing](VoxelBlock& block) {
        block.facing = facing;
    });
}

bool VoxelMap::RotateBlockCW(const VoxelCoord& coord) {
    return ModifyBlockOrientation(coord, [](VoxelBlock& block) {
        RotateBlockClockwise(block.facing, block.quarterTurn);
    });
}

bool VoxelMap::RotateBlockCCW(const VoxelCoord& coord) {
    return ModifyBlockOrientation(coord, [](VoxelBlock& block) {
        RotateBlockCounterClockwise(block.facing, block.quarterTurn);
    });
}

const VoxelChunkOccupancy* VoxelMap::FindChunkOccupancy(const VoxelChunkCoord& chunk) const {
    auto it = m_chunks.find(chunk);
    if (it == m_chunks.end()) {
        return nullptr;
    }
    return &it->second;
}

bool VoxelMap::HasChunk(const VoxelChunkCoord& chunk) const {
    return m_chunks.find(chunk) != m_chunks.end();
}

bool VoxelMap::TryGetCoordBounds(VoxelCoord& outMin, VoxelCoord& outMax) const {
    if (m_chunks.empty()) {
        return false;
    }

    int minCx = (std::numeric_limits<int>::max)();
    int minCy = (std::numeric_limits<int>::max)();
    int minCz = (std::numeric_limits<int>::max)();
    int maxCx = (std::numeric_limits<int>::lowest)();
    int maxCy = (std::numeric_limits<int>::lowest)();
    int maxCz = (std::numeric_limits<int>::lowest)();

    for (const auto& [cc, occ] : m_chunks) {
        if (occ.count == 0) {
            continue;
        }
        minCx = (std::min)(minCx, cc.cx);
        minCy = (std::min)(minCy, cc.cy);
        minCz = (std::min)(minCz, cc.cz);
        maxCx = (std::max)(maxCx, cc.cx);
        maxCy = (std::max)(maxCy, cc.cy);
        maxCz = (std::max)(maxCz, cc.cz);
    }

    if (minCx > maxCx) {
        return false;
    }

    outMin = VoxelCoord{ minCx * CHUNK_SIZE, minCy * CHUNK_SIZE, minCz * CHUNK_SIZE };
    outMax = VoxelCoord{
        (maxCx + 1) * CHUNK_SIZE - 1,
        (maxCy + 1) * CHUNK_SIZE - 1,
        (maxCz + 1) * CHUNK_SIZE - 1
    };
    return true;
}

std::vector<VoxelBlock> VoxelMap::GetAllBlocks() const {
    std::vector<VoxelBlock> result;
    result.reserve(m_blocks.size());
    for (const auto& kv : m_blocks) {
        result.push_back(kv.second);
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

std::set<VoxelChunkCoord> VoxelMap::ConsumeDirtyChunks() {
    std::set<VoxelChunkCoord> out;
    out.swap(m_dirtyChunks);
    return out;
}

void VoxelMap::MarkChunkDirty(const VoxelCoord& coord, bool includeBoundaryNeighbors) {
    const VoxelChunkCoord cc = ToChunkCoord(coord);
    m_dirtyChunks.insert(cc);

    if (!includeBoundaryNeighbors) {
        return;
    }

    int lx = 0, ly = 0, lz = 0;
    ToLocalCoord(coord, lx, ly, lz);
    if (lx == 0) m_dirtyChunks.insert({ cc.cx - 1, cc.cy, cc.cz });
    if (lx == CHUNK_SIZE - 1) m_dirtyChunks.insert({ cc.cx + 1, cc.cy, cc.cz });
    if (ly == 0) m_dirtyChunks.insert({ cc.cx, cc.cy - 1, cc.cz });
    if (ly == CHUNK_SIZE - 1) m_dirtyChunks.insert({ cc.cx, cc.cy + 1, cc.cz });
    if (lz == 0) m_dirtyChunks.insert({ cc.cx, cc.cy, cc.cz - 1 });
    if (lz == CHUNK_SIZE - 1) m_dirtyChunks.insert({ cc.cx, cc.cy, cc.cz + 1 });
}

} // namespace Core3D
