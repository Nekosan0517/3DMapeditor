#pragma once

#include "core3d/VoxelBounds.h"
#include "core3d/VoxelTypes.h"
#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Core3D {

// Compact 16x16x16 occupancy bitset (512 bytes) for O(1) chunk-local lookup,
// fast sparse iteration, and 64-bit word-level rectangular box bit operations.
struct VoxelChunkOccupancy {
    static constexpr int SIZE = 16;
    static constexpr size_t VOLUME = 16 * 16 * 16;
    static constexpr size_t WORD_COUNT = VOLUME / 64;

    std::array<uint64_t, WORD_COUNT> bits{};
    uint16_t count = 0;

    static constexpr int LocalIndex(int lx, int ly, int lz) noexcept {
        return ((ly & 15) << 8) | ((lz & 15) << 4) | (lx & 15);
    }

    static constexpr void BuildZGroupMasks(
        int x0, int z0, int x1, int z1, uint64_t outMasks[4]) noexcept {
        outMasks[0] = outMasks[1] = outMasks[2] = outMasks[3] = 0;
        const uint64_t xMask = static_cast<uint64_t>(((1u << (x1 - x0 + 1)) - 1u) << x0);
        for (int lz = z0; lz <= z1; ++lz) {
            outMasks[lz >> 2] |= (xMask << ((lz & 3) << 4));
        }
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

    // Sets all bits in inclusive chunk-local box [x0..x1] x [y0..y1] x [z0..z1]; returns newly set count.
    size_t SetBox(int x0, int y0, int z0, int x1, int y1, int z1) noexcept {
        uint64_t zMasks[4];
        BuildZGroupMasks(x0, z0, x1, z1, zMasks);
        const int g0 = z0 >> 2;
        const int g1 = z1 >> 2;
        size_t added = 0;
        for (int ly = y0; ly <= y1; ++ly) {
            const size_t baseW = static_cast<size_t>(ly) << 2;
            for (int g = g0; g <= g1; ++g) {
                const uint64_t mask = zMasks[g];
                uint64_t& word = bits[baseW + static_cast<size_t>(g)];
                const uint64_t newlySet = mask & ~word;
                if (newlySet != 0) {
                    word |= mask;
                    added += static_cast<size_t>(std::popcount(newlySet));
                }
            }
        }
        count = static_cast<uint16_t>(count + added);
        return added;
    }

    // Clears all bits in inclusive chunk-local box [x0..x1] x [y0..y1] x [z0..z1]; returns cleared count.
    size_t ClearBox(int x0, int y0, int z0, int x1, int y1, int z1) noexcept {
        uint64_t zMasks[4];
        BuildZGroupMasks(x0, z0, x1, z1, zMasks);
        const int g0 = z0 >> 2;
        const int g1 = z1 >> 2;
        size_t removed = 0;
        for (int ly = y0; ly <= y1; ++ly) {
            const size_t baseW = static_cast<size_t>(ly) << 2;
            for (int g = g0; g <= g1; ++g) {
                const uint64_t mask = zMasks[g];
                uint64_t& word = bits[baseW + static_cast<size_t>(g)];
                const uint64_t cleared = word & mask;
                if (cleared != 0) {
                    word &= ~mask;
                    removed += static_cast<size_t>(std::popcount(cleared));
                }
            }
        }
        count = static_cast<uint16_t>(count - removed);
        return removed;
    }

    // Returns true if any bit in inclusive chunk-local box [x0..x1] x [y0..y1] x [z0..z1] is set.
    bool IntersectsBox(int x0, int y0, int z0, int x1, int y1, int z1) const noexcept {
        uint64_t zMasks[4];
        BuildZGroupMasks(x0, z0, x1, z1, zMasks);
        const int g0 = z0 >> 2;
        const int g1 = z1 >> 2;
        for (int ly = y0; ly <= y1; ++ly) {
            const size_t baseW = static_cast<size_t>(ly) << 2;
            for (int g = g0; g <= g1; ++g) {
                if ((bits[baseW + static_cast<size_t>(g)] & zMasks[g]) != 0) {
                    return true;
                }
            }
        }
        return false;
    }
};

// Lightweight per-chunk index entry for multi-block footprints (1x1x1 blocks are never stored here).
struct MultiBlockOccupancyRef {
    VoxelCoord anchor{};
    VoxelBounds bounds{};
};

// Inclusive chunk-local integer box [0..15]^3.
struct VoxelChunkLocalBox {
    int x0 = 0, y0 = 0, z0 = 0;
    int x1 = 0, y1 = 0, z1 = 0;

    static bool TryFromWorldBounds(
        const VoxelChunkCoord& cc, const VoxelBounds& bounds, VoxelChunkLocalBox& outBox) noexcept {
        const int64_t baseX = static_cast<int64_t>(cc.cx) * VoxelChunkOccupancy::SIZE;
        const int64_t baseY = static_cast<int64_t>(cc.cy) * VoxelChunkOccupancy::SIZE;
        const int64_t baseZ = static_cast<int64_t>(cc.cz) * VoxelChunkOccupancy::SIZE;
        const int64_t x0 = (bounds.min.x > baseX) ? (static_cast<int64_t>(bounds.min.x) - baseX) : 0;
        const int64_t x1 = (bounds.max.x < baseX + 15) ? (static_cast<int64_t>(bounds.max.x) - baseX) : 15;
        const int64_t y0 = (bounds.min.y > baseY) ? (static_cast<int64_t>(bounds.min.y) - baseY) : 0;
        const int64_t y1 = (bounds.max.y < baseY + 15) ? (static_cast<int64_t>(bounds.max.y) - baseY) : 15;
        const int64_t z0 = (bounds.min.z > baseZ) ? (static_cast<int64_t>(bounds.min.z) - baseZ) : 0;
        const int64_t z1 = (bounds.max.z < baseZ + 15) ? (static_cast<int64_t>(bounds.max.z) - baseZ) : 15;
        if (x0 > x1 || y0 > y1 || z0 > z1) {
            return false;
        }
        outBox = {
            static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(z0),
            static_cast<int>(x1), static_cast<int>(y1), static_cast<int>(z1)
        };
        return true;
    }
};

// Result of atomic batch collision validation against remaining map occupancy and intra-batch overlap.
struct BatchValidationResult {
    bool valid = true;
    size_t mapConflictCount = 0;
    size_t selfConflictCount = 0;
    size_t invalidBoundsCount = 0;
    std::optional<VoxelCoord> firstConflictAnchor;
};

// 3D voxel grid map container with chunk occupancy indexing, hybrid multi-block spatial index,
// dirty tracking, and block orientation support.
class VoxelMap {
public:
    static constexpr int CHUNK_SIZE = 16;
    using BlockMap = std::unordered_map<VoxelCoord, VoxelBlock, VoxelCoordHash>;
    using ChunkOccupancyMap = std::unordered_map<VoxelChunkCoord, VoxelChunkOccupancy, VoxelChunkCoordHash>;
    using ChunkMultiBlockMap = std::unordered_map<VoxelChunkCoord, std::vector<MultiBlockOccupancyRef>, VoxelChunkCoordHash>;
    using DirtyChunkSet = std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>;

    void Clear();
    void Reserve(size_t expectedBlockCount);

    // Inserts or updates an anchor block. Returns false without corrupting occupancy if the block's
    // footprint overlaps any other anchor's occupied cells or overflows int32 coordinates.
    bool SetBlock(const VoxelBlock& block);
    bool SetBlock(VoxelBlock&& block);
    // Bulk-load API (avoids per-block dirty-set updates); skips conflicting blocks (first-wins).
    // Call FinishBulkLoad() after inserting all blocks.
    bool LoadBlockBulk(VoxelBlock&& block);
    void FinishBulkLoad();
    bool RemoveBlock(const VoxelCoord& coord);

    // Anchor-only lookup (returns nullptr for dependent cells of a multi-block).
    std::optional<VoxelBlock> GetBlock(const VoxelCoord& coord) const;
    const VoxelBlock* FindBlock(const VoxelCoord& coord) const;
    // Cell occupancy lookup (returns true for both 1x1x1 blocks and any cell of a multi-block).
    bool HasBlock(const VoxelCoord& coord) const;

    // Multi-block spatial queries.
    std::optional<VoxelCoord> ResolveAnchor(const VoxelCoord& coord) const;
    const VoxelBlock* FindOccupyingBlock(const VoxelCoord& coord) const;
    bool HasOverlap(
        const VoxelBounds& bounds,
        const std::optional<VoxelCoord>& ignoreAnchor = std::nullopt) const;
    bool CanPlaceBlock(
        const VoxelBlock& block,
        const std::optional<VoxelCoord>& ignoreAnchor = std::nullopt) const;
    std::vector<VoxelCoord> GetAnchorsInBounds(const VoxelBounds& bounds) const;
    BatchValidationResult ValidateBatchMutation(
        const std::vector<VoxelBlock>& blocksToSet,
        const std::vector<VoxelCoord>& coordsToRemove) const;

    // Verifies full consistency across m_blocks, m_chunks bitsets/counts, and m_chunkMultiBlocks.
    bool VerifyIntegrity(std::string* outError = nullptr) const;

    const BlockMap& GetBlockMap() const { return m_blocks; }
    const ChunkOccupancyMap& GetChunkOccupancyMap() const { return m_chunks; }
    const ChunkMultiBlockMap& GetChunkMultiBlockMap() const { return m_chunkMultiBlocks; }
    const VoxelChunkOccupancy* FindChunkOccupancy(const VoxelChunkCoord& chunk) const;
    const std::vector<MultiBlockOccupancyRef>* FindChunkMultiBlocks(const VoxelChunkCoord& chunk) const;
    bool TryGetCoordBounds(VoxelCoord& outMin, VoxelCoord& outMax) const;

    std::vector<VoxelCoord> GetAllCoords() const;
    std::vector<VoxelCoord> GetCoordsInBounds(const VoxelBounds& bounds) const;
    size_t GetBlockCount() const { return m_blocks.size(); }

    float GetVoxelSize() const { return m_voxelSize; }
    void SetVoxelSize(float size);

    uint64_t GetMutationVersion() const { return m_mutationVersion; }
    uint64_t GetResetVersion() const { return m_resetVersion; }

    static VoxelChunkCoord ToChunkCoord(const VoxelCoord& coord) noexcept;
    static void ToLocalCoord(const VoxelCoord& coord, int& outLx, int& outLy, int& outLz) noexcept;
    DirtyChunkSet ConsumeDirtyChunks();

private:
    void MarkChunkDirty(const VoxelChunkCoord& cc, int lx, int ly, int lz, bool includeBoundaryNeighbors);
    void MarkBoundsDirty(const VoxelBounds& bounds, bool includeBoundaryNeighbors);
    void RegisterBlockOccupancy(const VoxelBounds& bounds, const VoxelCoord& anchor, bool isMultiBlock);
    void UnregisterBlockOccupancy(const VoxelBounds& bounds, const VoxelCoord& anchor, bool isMultiBlock);

    BlockMap m_blocks;
    ChunkOccupancyMap m_chunks;
    ChunkMultiBlockMap m_chunkMultiBlocks;
    DirtyChunkSet m_dirtyChunks;
    float m_voxelSize = 1.0f;
    uint64_t m_mutationVersion = 0;
    uint64_t m_resetVersion = 0;
};

} // namespace Core3D
