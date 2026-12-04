#include "core3d/VoxelMap.h"

#include <cmath>

namespace Core3D {

void VoxelMap::Clear() {
    m_blocks.clear();
    m_dirtyChunks.clear();
}

void VoxelMap::SetBlock(const VoxelBlock& block) {
    m_blocks[block.coord] = block;
    MarkChunkDirty(block.coord);
}

bool VoxelMap::RemoveBlock(const VoxelCoord& coord) {
    auto it = m_blocks.find(coord);
    if (it == m_blocks.end()) {
        return false;
    }
    m_blocks.erase(it);
    MarkChunkDirty(coord);
    return true;
}

std::optional<VoxelBlock> VoxelMap::GetBlock(const VoxelCoord& coord) const {
    auto it = m_blocks.find(coord);
    if (it == m_blocks.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool VoxelMap::HasBlock(const VoxelCoord& coord) const {
    return m_blocks.find(coord) != m_blocks.end();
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

std::vector<VoxelBlock> VoxelMap::GetAllBlocks() const {
    std::vector<VoxelBlock> result;
    result.reserve(m_blocks.size());
    for (const auto& kv : m_blocks) {
        result.push_back(kv.second);
    }
    return result;
}

VoxelChunkCoord VoxelMap::ToChunkCoord(const VoxelCoord& coord) {
    auto floorDiv = [](int a, int b) {
        return static_cast<int>(std::floor(static_cast<double>(a) / static_cast<double>(b)));
    };
    return VoxelChunkCoord{
        floorDiv(coord.x, CHUNK_SIZE),
        floorDiv(coord.y, CHUNK_SIZE),
        floorDiv(coord.z, CHUNK_SIZE)
    };
}

std::set<VoxelChunkCoord> VoxelMap::ConsumeDirtyChunks() {
    std::set<VoxelChunkCoord> out;
    out.swap(m_dirtyChunks);
    return out;
}

void VoxelMap::MarkChunkDirty(const VoxelCoord& coord) {
    m_dirtyChunks.insert(ToChunkCoord(coord));
}

} // namespace Core3D
