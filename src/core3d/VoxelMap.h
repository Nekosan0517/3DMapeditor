#pragma once

#include "core3d/VoxelTypes.h"
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

namespace Core3D {

// 3D voxel grid map container with chunk dirty tracking and block orientation support.
class VoxelMap {
public:
    static constexpr int CHUNK_SIZE = 16;

    void Clear();

    void SetBlock(const VoxelBlock& block);
    bool RemoveBlock(const VoxelCoord& coord);
    std::optional<VoxelBlock> GetBlock(const VoxelCoord& coord) const;
    bool HasBlock(const VoxelCoord& coord) const;

    // Orientation / rotation helpers for functional blocks.
    bool SetBlockFacing(const VoxelCoord& coord, BlockFacing facing);
    bool RotateBlockCW(const VoxelCoord& coord);
    bool RotateBlockCCW(const VoxelCoord& coord);

    std::vector<VoxelBlock> GetAllBlocks() const;
    size_t GetBlockCount() const { return m_blocks.size(); }

    float GetVoxelSize() const { return m_voxelSize; }
    void SetVoxelSize(float size) {
        if (size > 0.0f) {
            m_voxelSize = size;
        }
    }

    static VoxelChunkCoord ToChunkCoord(const VoxelCoord& coord);
    std::set<VoxelChunkCoord> ConsumeDirtyChunks();

private:
    // Side effect: mutates block in m_blocks, sets hasOrientation=true, and marks its chunk dirty.
    template <typename Fn>
    bool ModifyBlockOrientation(const VoxelCoord& coord, Fn&& mutate) {
        auto it = m_blocks.find(coord);
        if (it == m_blocks.end()) {
            return false;
        }
        mutate(it->second);
        it->second.hasOrientation = true;
        MarkChunkDirty(coord);
        return true;
    }

    void MarkChunkDirty(const VoxelCoord& coord);

    std::unordered_map<VoxelCoord, VoxelBlock, VoxelCoordHash> m_blocks;
    std::set<VoxelChunkCoord> m_dirtyChunks;
    float m_voxelSize = 1.0f;
};

} // namespace Core3D
