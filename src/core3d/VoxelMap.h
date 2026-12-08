#pragma once

#include "core3d/VoxelTypes.h"
#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

namespace Core3D {

// Compact 16x16x16 occupancy bitset (512 bytes) for O(1) chunk-local lookup and fast sparse iteration.
struct VoxelChunkOccupancy {
    static constexpr int SIZE = 16;
    static constexpr size_t VOLUME = 16 * 16 * 16;
    static constexpr size_t WORD_COUNT = VOLUME / 64;

    std::array<uint64_t, WORD_COUNT> bits{};
    uint16_t count = 0;

    static constexpr int LocalIndex(int lx, int ly, int lz) noexcept {
        return ((ly & 15) << 8) | ((lz & 15) << 4) | (lx & 15);
    }

    bool Test(int lx, int ly, int lz) const noexcept {
        const int idx = LocalIndex(lx, ly, lz);
        return (bits[static_cast<size_t>(idx >> 6)] & (1ULL << (idx & 63))) != 0;
    }

    bool Set(int lx, int ly, int lz) noexcept {
        const int idx = LocalIndex(lx, ly, lz);
        uint64_t& word = bits[static_cast<size_t>(idx >> 6)];
        const uint64_t mask = 1ULL << (idx & 63);
        if ((word & mask) != 0) {
            return false;
        }
        word |= mask;
        ++count;
        return true;
    }

    bool Clear(int lx, int ly, int lz) noexcept {
        const int idx = LocalIndex(lx, ly, lz);
        uint64_t& word = bits[static_cast<size_t>(idx >> 6)];
        const uint64_t mask = 1ULL << (idx & 63);
        if ((word & mask) == 0) {
            return false;
        }
        word &= ~mask;
        --count;
        return true;
    }
};

// 3D voxel grid map container with chunk occupancy indexing, dirty tracking, and block orientation support.
class VoxelMap {
public:
    static constexpr int CHUNK_SIZE = 16;
    using BlockMap = std::unordered_map<VoxelCoord, VoxelBlock, VoxelCoordHash>;
    using ChunkOccupancyMap = std::unordered_map<VoxelChunkCoord, VoxelChunkOccupancy, VoxelChunkCoordHash>;

    void Clear();

    void SetBlock(const VoxelBlock& block);
    bool RemoveBlock(const VoxelCoord& coord);
    std::optional<VoxelBlock> GetBlock(const VoxelCoord& coord) const;
    const VoxelBlock* FindBlock(const VoxelCoord& coord) const;
    bool HasBlock(const VoxelCoord& coord) const;

    // Orientation / rotation helpers for functional blocks.
    bool SetBlockFacing(const VoxelCoord& coord, BlockFacing facing);
    bool RotateBlockCW(const VoxelCoord& coord);
    bool RotateBlockCCW(const VoxelCoord& coord);

    const BlockMap& GetBlockMap() const { return m_blocks; }
    const ChunkOccupancyMap& GetChunkOccupancyMap() const { return m_chunks; }
    const VoxelChunkOccupancy* FindChunkOccupancy(const VoxelChunkCoord& chunk) const;
    bool HasChunk(const VoxelChunkCoord& chunk) const;
    bool TryGetCoordBounds(VoxelCoord& outMin, VoxelCoord& outMax) const;

    std::vector<VoxelBlock> GetAllBlocks() const;
    size_t GetBlockCount() const { return m_blocks.size(); }

    float GetVoxelSize() const { return m_voxelSize; }
    void SetVoxelSize(float size);

    uint64_t GetMutationVersion() const { return m_mutationVersion; }
    uint64_t GetResetVersion() const { return m_resetVersion; }

    static VoxelChunkCoord ToChunkCoord(const VoxelCoord& coord) noexcept;
    static void ToLocalCoord(const VoxelCoord& coord, int& outLx, int& outLy, int& outLz) noexcept;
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
        MarkChunkDirty(coord, false);
        ++m_mutationVersion;
        return true;
    }

    void MarkChunkDirty(const VoxelCoord& coord, bool includeBoundaryNeighbors);

    BlockMap m_blocks;
    ChunkOccupancyMap m_chunks;
    std::set<VoxelChunkCoord> m_dirtyChunks;
    float m_voxelSize = 1.0f;
    uint64_t m_mutationVersion = 0;
    uint64_t m_resetVersion = 0;
};

} // namespace Core3D
