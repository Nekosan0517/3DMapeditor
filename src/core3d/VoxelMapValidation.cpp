#include "core3d/VoxelMap.h"

#include "core3d/VoxelFootprint.h"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace Core3D {

namespace {

bool ChunkIntersectsBoxWithRemovedMask(
    const VoxelChunkOccupancy& occ,
    const VoxelChunkOccupancy* removedMask,
    const VoxelChunkLocalBox& queryBox) noexcept {

    if (!removedMask) {
        return occ.IntersectsBox(queryBox.x0, queryBox.y0, queryBox.z0, queryBox.x1, queryBox.y1, queryBox.z1);
    }

    uint64_t qMasks[4];
    VoxelChunkOccupancy::BuildZGroupMasks(queryBox.x0, queryBox.z0, queryBox.x1, queryBox.z1, qMasks);
    const int g0 = queryBox.z0 >> 2;
    const int g1 = queryBox.z1 >> 2;
    for (int ly = queryBox.y0; ly <= queryBox.y1; ++ly) {
        const size_t baseW = static_cast<size_t>(ly) << 2;
        for (int g = g0; g <= g1; ++g) {
            const size_t w = baseW + static_cast<size_t>(g);
            const uint64_t remaining = occ.bits[w] & ~removedMask->bits[w];
            if ((remaining & qMasks[g]) != 0) {
                return true;
            }
        }
    }
    return false;
}

void MarkBoundsInOccupancyMap(VoxelMap::ChunkOccupancyMap& dstMap, const VoxelBounds& bounds) {
    const VoxelChunkCoord minC = VoxelMap::ToChunkCoord(bounds.min);
    const VoxelChunkCoord maxC = VoxelMap::ToChunkCoord(bounds.max);
    for (int cy = minC.cy; cy <= maxC.cy; ++cy) {
        for (int cz = minC.cz; cz <= maxC.cz; ++cz) {
            for (int cx = minC.cx; cx <= maxC.cx; ++cx) {
                const VoxelChunkCoord cc{ cx, cy, cz };
                VoxelChunkLocalBox box;
                if (VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, box)) {
                    dstMap[cc].SetBox(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1);
                }
            }
        }
    }
}

} // namespace

BatchValidationResult VoxelMap::ValidateBatchMutation(
    const std::vector<VoxelBlock>& blocksToSet,
    const std::vector<VoxelCoord>& coordsToRemove) const {

    BatchValidationResult res;
    if (blocksToSet.empty()) {
        return res;
    }

    // Deduplicate final placements per anchor deterministically (last write wins, matching VoxelBatchCommand).
    std::unordered_map<VoxelCoord, size_t, VoxelCoordHash> lastIndexByAnchor;
    lastIndexByAnchor.reserve(blocksToSet.size());
    for (size_t i = 0; i < blocksToSet.size(); ++i) {
        lastIndexByAnchor[blocksToSet[i].coord] = i;
    }

    std::vector<const VoxelBlock*> finalBlocks;
    finalBlocks.reserve(lastIndexByAnchor.size());
    for (size_t i = 0; i < blocksToSet.size(); ++i) {
        if (lastIndexByAnchor[blocksToSet[i].coord] == i) {
            finalBlocks.push_back(&blocksToSet[i]);
        }
    }

    // Build occupancy masks for all existing anchors removed or replaced by this batch.
    std::unordered_set<VoxelCoord, VoxelCoordHash> vacatedAnchors;
    vacatedAnchors.reserve(coordsToRemove.size() + finalBlocks.size());
    for (const auto& c : coordsToRemove) {
        vacatedAnchors.insert(c);
    }
    for (const VoxelBlock* b : finalBlocks) {
        vacatedAnchors.insert(b->coord);
    }

    ChunkOccupancyMap removedMasks;
    for (const auto& anchor : vacatedAnchors) {
        if (const VoxelBlock* existing = FindBlock(anchor)) {
            MarkBoundsInOccupancyMap(removedMasks, GetBlockOccupiedBounds(*existing));
        }
    }

    // Validate each final block against remaining map occupancy and intra-batch overlap.
    ChunkOccupancyMap placedMasks;
    for (const VoxelBlock* blockPtr : finalBlocks) {
        const VoxelBlock& block = *blockPtr;
        VoxelBounds bounds;
        if (!TryComputeOccupiedBounds(block.coord, block.footprint, block.facing, block.quarterTurn, bounds)) {
            res.valid = false;
            ++res.invalidBoundsCount;
            if (!res.firstConflictAnchor) res.firstConflictAnchor = block.coord;
            continue;
        }

        bool mapConflict = false;
        bool selfConflict = false;
        const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
        const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
        for (int cy = minC.cy; cy <= maxC.cy && !(mapConflict && selfConflict); ++cy) {
            for (int cz = minC.cz; cz <= maxC.cz && !(mapConflict && selfConflict); ++cz) {
                for (int cx = minC.cx; cx <= maxC.cx && !(mapConflict && selfConflict); ++cx) {
                    const VoxelChunkCoord cc{ cx, cy, cz };
                    VoxelChunkLocalBox box;
                    if (!VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, box)) {
                        continue;
                    }
                    if (!mapConflict) {
                        if (const VoxelChunkOccupancy* occ = FindChunkOccupancy(cc)) {
                            auto rmIt = removedMasks.find(cc);
                            const VoxelChunkOccupancy* rmPtr = (rmIt != removedMasks.end()) ? &rmIt->second : nullptr;
                            if (ChunkIntersectsBoxWithRemovedMask(*occ, rmPtr, box)) {
                                mapConflict = true;
                            }
                        }
                    }
                    if (!selfConflict) {
                        if (auto plIt = placedMasks.find(cc); plIt != placedMasks.end()) {
                            if (plIt->second.IntersectsBox(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1)) {
                                selfConflict = true;
                            }
                        }
                    }
                }
            }
        }

        if (mapConflict || selfConflict) {
            res.valid = false;
            if (mapConflict) ++res.mapConflictCount;
            if (selfConflict) ++res.selfConflictCount;
            if (!res.firstConflictAnchor) res.firstConflictAnchor = block.coord;
            continue;
        }

        MarkBoundsInOccupancyMap(placedMasks, bounds);
    }

    return res;
}

bool VoxelMap::VerifyIntegrity(std::string* outError) const {
    auto fail = [&](const std::string& msg) {
        if (outError) *outError = msg;
        return false;
    };

    ChunkOccupancyMap expectedChunks;
    ChunkMultiBlockMap expectedMulti;

    for (const auto& [coord, block] : m_blocks) {
        if (block.coord != coord) {
            return fail("Block key/coord mismatch at " + FormatCoord(coord));
        }
        VoxelBounds bounds;
        if (!TryComputeOccupiedBounds(block.coord, block.footprint, block.facing, block.quarterTurn, bounds)) {
            return fail("Block occupied bounds overflow at " + FormatCoord(coord));
        }
        const bool isMulti = !block.footprint.IsUnit();
        const VoxelChunkCoord minC = ToChunkCoord(bounds.min);
        const VoxelChunkCoord maxC = ToChunkCoord(bounds.max);
        for (int cy = minC.cy; cy <= maxC.cy; ++cy) {
            for (int cz = minC.cz; cz <= maxC.cz; ++cz) {
                for (int cx = minC.cx; cx <= maxC.cx; ++cx) {
                    const VoxelChunkCoord cc{ cx, cy, cz };
                    VoxelChunkLocalBox box;
                    if (!VoxelChunkLocalBox::TryFromWorldBounds(cc, bounds, box)) continue;
                    auto& occ = expectedChunks[cc];
                    if (occ.IntersectsBox(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1)) {
                        return fail("Overlapping occupied cells detected at anchor " + FormatCoord(coord));
                    }
                    occ.SetBox(box.x0, box.y0, box.z0, box.x1, box.y1, box.z1);
                    if (isMulti) {
                        expectedMulti[cc].push_back(MultiBlockOccupancyRef{ coord, bounds });
                    }
                }
            }
        }
    }

    if (m_chunks.size() != expectedChunks.size()) {
        return fail("Chunk occupancy map size mismatch");
    }
    for (const auto& [cc, actual] : m_chunks) {
        if (actual.count == 0) {
            return fail("Empty chunk occupancy entry retained");
        }
        size_t popSum = 0;
        for (uint64_t w : actual.bits) popSum += static_cast<size_t>(std::popcount(w));
        if (popSum != actual.count) {
            return fail("Chunk occupancy bit count mismatch");
        }
        auto it = expectedChunks.find(cc);
        if (it == expectedChunks.end() || it->second.bits != actual.bits || it->second.count != actual.count) {
            return fail("Chunk occupancy bits mismatch");
        }
    }

    if (m_chunkMultiBlocks.size() != expectedMulti.size()) {
        return fail("Chunk multi-block index size mismatch");
    }
    for (const auto& [cc, actualList] : m_chunkMultiBlocks) {
        if (actualList.empty()) {
            return fail("Empty chunk multi-block list retained");
        }
        auto it = expectedMulti.find(cc);
        if (it == expectedMulti.end() || it->second.size() != actualList.size()) {
            return fail("Chunk multi-block list count mismatch");
        }
        for (const auto& expRef : it->second) {
            const bool found = std::any_of(actualList.begin(), actualList.end(), [&](const MultiBlockOccupancyRef& r) {
                return r.anchor == expRef.anchor && r.bounds == expRef.bounds;
            });
            if (!found) {
                return fail("Missing multi-block index entry for anchor " + FormatCoord(expRef.anchor));
            }
        }
    }

    return true;
}

} // namespace Core3D

