#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelLightGrid.h"

#include "core3d/BlockVisualResolver.h"
#include "core3d/VoxelFaceTable.h"
#include "core3d/VoxelFootprint.h"
#include "core3d/VoxelOrientation.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <queue>

namespace Core3D {

namespace {

constexpr float kMaxChannelLight = 1.6f;
constexpr float kTurnPenalty = 0.9f;
constexpr float kPartialBlockPenalty = 1.5f;
constexpr float kIndirectLightScale = 0.20f;
constexpr float kMaxLightRange = 24.0f;

inline float BlendChannel(float existing, float incoming) noexcept {
    return (std::min)(kMaxChannelLight, (std::max)(existing, incoming) + 0.15f * (std::min)(existing, incoming));
}

inline bool LightDiffers(const LightRGB& a, const LightRGB& b) noexcept {
    return std::abs(a.r - b.r) > 1e-3f || std::abs(a.g - b.g) > 1e-3f || std::abs(a.b - b.b) > 1e-3f;
}

void MarkCellNeighborhoodChunks(
    const VoxelCoord& c,
    const VoxelMap& map,
    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks) {
    const VoxelChunkCoord minC = VoxelMap::ToChunkCoord({ c.x - 1, c.y - 1, c.z - 1 });
    const VoxelChunkCoord maxC = VoxelMap::ToChunkCoord({ c.x + 1, c.y + 1, c.z + 1 });
    for (int cy = minC.cy; cy <= maxC.cy; ++cy) {
        for (int cz = minC.cz; cz <= maxC.cz; ++cz) {
            for (int cx = minC.cx; cx <= maxC.cx; ++cx) {
                const VoxelChunkCoord cc{ cx, cy, cz };
                if (const auto* occ = map.FindChunkOccupancy(cc); occ && occ->count > 0) outChunks.insert(cc);
            }
        }
    }
}

} // namespace

void VoxelLightGrid::Clear() {
    m_faceMasks.clear();
    m_sourceIndexByPos.clear();
    m_sources.clear();
    m_litCells.clear();
}

void VoxelLightGrid::Build(
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    bool computePropagation) {

    Clear();
    const auto& occMap = map.GetChunkOccupancyMap();
    if (occMap.empty()) return;

    VoxelCoord minBound{ (std::numeric_limits<int>::max)(), (std::numeric_limits<int>::max)(), (std::numeric_limits<int>::max)() };
    VoxelCoord maxBound{ (std::numeric_limits<int>::min)(), (std::numeric_limits<int>::min)(), (std::numeric_limits<int>::min)() };
    BlockVisualCache visualCache;
    ResolvedBlockVisual scratchVis;

    for (const auto& [cc, occ] : occMap) {
        if (occ.count == 0) continue;
        const int baseX = cc.cx * VoxelMap::CHUNK_SIZE;
        const int baseY = cc.cy * VoxelMap::CHUNK_SIZE;
        const int baseZ = cc.cz * VoxelMap::CHUNK_SIZE;

        for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
            for (uint64_t bits = occ.bits[w]; bits != 0; bits &= (bits - 1)) {
                const int idx = static_cast<int>(w * 64) + std::countr_zero(bits);
                const VoxelCoord coord{ baseX + (idx & 15), baseY + ((idx >> 8) & 15), baseZ + ((idx >> 4) & 15) };
                const VoxelBlock* block = map.FindBlock(coord);
                if (!block) continue;

                const ResolvedBlockVisual& vis = ResolveBlockVisualRef(*block, registry, modelCache, visualCache, scratchVis);
                if (computePropagation) {
                    const VoxelBounds occBounds = GetBlockOccupiedBounds(*block);
                    const uint8_t worldMask = block->footprint.IsUnit()
                        ? RotateFaceMaskToWorld(vis.localOpaqueFaceMask, block->facing, block->quarterTurn)
                        : 0u;
                    if (worldMask != 0u) m_faceMasks.emplace(coord, worldMask);
                    minBound.x = (std::min)(minBound.x, occBounds.min.x); maxBound.x = (std::max)(maxBound.x, occBounds.max.x);
                    minBound.y = (std::min)(minBound.y, occBounds.min.y); maxBound.y = (std::max)(maxBound.y, occBounds.max.y);
                    minBound.z = (std::min)(minBound.z, occBounds.min.z); maxBound.z = (std::max)(maxBound.z, occBounds.max.z);
                }

                if (vis.isEmissive && vis.light.intensity > 1e-4f && vis.light.range > 1e-4f) {
                    m_sourceIndexByPos[coord] = m_sources.size();
                    m_sources.push_back({
                        coord,
                        { vis.light.color.r / 255.0f, vis.light.color.g / 255.0f, vis.light.color.b / 255.0f },
                        vis.light.intensity,
                        (std::min)(vis.light.range, kMaxLightRange)
                    });
                }
                else if (vis.model && !vis.model->localLights.empty()) {
                    double sumR = 0.0, sumG = 0.0, sumB = 0.0;
                    float maxScale = 0.0f;
                    for (const auto& em : vis.model->localLights) {
                        sumR += em.color.r / 255.0; sumG += em.color.g / 255.0; sumB += em.color.b / 255.0;
                        maxScale = (std::max)(maxScale, em.intensityScale);
                    }
                    const double inv = 1.0 / static_cast<double>(vis.model->localLights.size());
                    const float intensity = vis.light.intensity * (std::max)(maxScale, 0.65f);
                    const float range = (std::min)(vis.light.range, kMaxLightRange);
                    if (intensity > 1e-4f && range > 1e-4f) {
                        m_sourceIndexByPos[coord] = m_sources.size();
                        m_sources.push_back({
                            coord,
                            { static_cast<float>(sumR * inv), static_cast<float>(sumG * inv), static_cast<float>(sumB * inv) },
                            intensity,
                            range
                        });
                    }
                }
            }
        }
    }

    if (!computePropagation || m_sources.empty()) {
        m_faceMasks.clear();
        return;
    }

    PropagateDirectAndIndirect();
    PropagateEnclosedRooms(minBound, maxBound);
}

void VoxelLightGrid::PropagateDirectAndIndirect() {
    auto addContribution = [&](const VoxelCoord& pos, const LightRGB& contrib) {
        auto it = m_litCells.find(pos);
        if (it == m_litCells.end()) {
            m_litCells.emplace(pos, LightRGB{
                (std::min)(kMaxChannelLight, contrib.r),
                (std::min)(kMaxChannelLight, contrib.g),
                (std::min)(kMaxChannelLight, contrib.b)
            });
        }
        else {
            it->second.r = BlendChannel(it->second.r, contrib.r);
            it->second.g = BlendChannel(it->second.g, contrib.g);
            it->second.b = BlendChannel(it->second.b, contrib.b);
        }
    };

    auto hasLineOfSight = [&](const VoxelCoord& origin, const VoxelCoord& target) -> bool {
        if (origin == target) return true;
        const float dx = static_cast<float>(target.x - origin.x);
        const float dy = static_cast<float>(target.y - origin.y);
        const float dz = static_cast<float>(target.z - origin.z);
        const int stepX = (dx > 0.0f) ? 1 : ((dx < 0.0f) ? -1 : 0);
        const int stepY = (dy > 0.0f) ? 1 : ((dy < 0.0f) ? -1 : 0);
        const int stepZ = (dz > 0.0f) ? 1 : ((dz < 0.0f) ? -1 : 0);
        const float tDeltaX = (stepX != 0) ? (1.0f / std::abs(dx)) : 1e30f;
        const float tDeltaY = (stepY != 0) ? (1.0f / std::abs(dy)) : 1e30f;
        const float tDeltaZ = (stepZ != 0) ? (1.0f / std::abs(dz)) : 1e30f;
        float tMaxX = (stepX != 0) ? (0.5f * tDeltaX) : 1e30f;
        float tMaxY = (stepY != 0) ? (0.5f * tDeltaY) : 1e30f;
        float tMaxZ = (stepZ != 0) ? (0.5f * tDeltaZ) : 1e30f;

        VoxelCoord cur = origin;
        const int maxIters = std::abs(target.x - origin.x) + std::abs(target.y - origin.y) + std::abs(target.z - origin.z) + 2;
        for (int iter = 0; iter < maxIters && !(cur == target); ++iter) {
            int dir = 0;
            VoxelCoord next = cur;
            if (tMaxX <= tMaxY && tMaxX <= tMaxZ) { next.x += stepX; tMaxX += tDeltaX; dir = (stepX > 0) ? 3 : 2; }
            else if (tMaxY <= tMaxZ)              { next.y += stepY; tMaxY += tDeltaY; dir = (stepY > 0) ? 4 : 5; }
            else                                  { next.z += stepZ; tMaxZ += tDeltaZ; dir = (stepZ > 0) ? 1 : 0; }

            if (!(cur == origin) && (GetFaceMask(cur) & (1u << dir)) != 0u) return false;
            const uint8_t nextMask = GetFaceMask(next);
            if ((nextMask & (1u << (dir ^ 1))) != 0u) return false;
            if (!(next == target) && nextMask == kAllVoxelFacesMask) return false;
            cur = next;
        }
        return true;
    };

    struct SearchNode {
        float cost = 0.0f;
        VoxelCoord pos{};
        int lastDir = -1;
        bool operator>(const SearchNode& o) const noexcept { return cost > o.cost; }
    };

    constexpr int kCostRadius = 36; // >= ceil(kMaxLightRange * 1.5f)
    constexpr int kCostDim = kCostRadius * 2 + 1;
    constexpr int kCostVolume = kCostDim * kCostDim * kCostDim;
    std::vector<float> bestCost(kCostVolume, 0.0f);
    std::vector<uint32_t> bestGen(kCostVolume, 0u);
    uint32_t curGen = 0u;
    std::priority_queue<SearchNode, std::vector<SearchNode>, std::greater<SearchNode>> pq;

    for (const auto& src : m_sources) {
        ++curGen;
        while (!pq.empty()) pq.pop();

        auto cellIndex = [&](const VoxelCoord& p) noexcept -> int {
            const int dx = p.x - src.coord.x + kCostRadius;
            const int dy = p.y - src.coord.y + kCostRadius;
            const int dz = p.z - src.coord.z + kCostRadius;
            if (static_cast<unsigned>(dx) >= static_cast<unsigned>(kCostDim) ||
                static_cast<unsigned>(dy) >= static_cast<unsigned>(kCostDim) ||
                static_cast<unsigned>(dz) >= static_cast<unsigned>(kCostDim)) {
                return -1;
            }
            return (dy * kCostDim + dz) * kCostDim + dx;
        };

        const float searchMaxCost = src.range * 1.5f;
        const int originIdx = cellIndex(src.coord);
        bestGen[originIdx] = curGen;
        bestCost[originIdx] = 0.0f;
        pq.push({ 0.0f, src.coord, -1 });

        while (!pq.empty()) {
            const SearchNode cur = pq.top();
            pq.pop();
            const int curIdx = cellIndex(cur.pos);
            if (curIdx < 0 || (bestGen[curIdx] == curGen && cur.cost > bestCost[curIdx] + 1e-4f)) continue;

            const bool isOrigin = (cur.cost <= 1e-4f);
            float atten = 0.0f;
            if (isOrigin) {
                atten = 1.0f;
            }
            else {
                const float dx = static_cast<float>(cur.pos.x - src.coord.x);
                const float dy = static_cast<float>(cur.pos.y - src.coord.y);
                const float dz = static_cast<float>(cur.pos.z - src.coord.z);
                const float distSq = dx * dx + dy * dy + dz * dz;
                const float rangeSq = src.range * src.range;
                if (distSq < rangeSq) {
                    if (hasLineOfSight(src.coord, cur.pos)) {
                        const float dist = std::sqrt(distSq);
                        const float t = (std::max)(0.0f, 1.0f - dist / src.range);
                        atten = 0.70f * (t * t) + 0.30f * t;
                    }
                    else if (cur.cost < src.range) {
                        const float t = (std::max)(0.0f, 1.0f - cur.cost / src.range);
                        atten = (t * t) * kIndirectLightScale;
                    }
                }
            }

            const float factor = src.intensity * atten;
            if (factor > 1e-3f) {
                addContribution(cur.pos, { src.color.r * factor, src.color.g * factor, src.color.b * factor });
            }

            const uint8_t curMask = isOrigin ? 0u : GetFaceMask(cur.pos);
            for (int d = 0; d < 6; ++d) {
                if ((curMask & (1u << d)) != 0u) continue;
                const auto& f = kVoxelFaces[d];
                const VoxelCoord nextPos{ cur.pos.x + f.dx, cur.pos.y + f.dy, cur.pos.z + f.dz };
                const int nextIdx = cellIndex(nextPos);
                if (nextIdx < 0) continue;
                const uint8_t nextMask = GetFaceMask(nextPos);
                if (nextMask == kAllVoxelFacesMask || (nextMask & (1u << (d ^ 1))) != 0u) continue;

                float stepCost = 1.0f;
                if (cur.lastDir >= 0 && cur.lastDir != d) stepCost += kTurnPenalty;
                if (nextMask != 0u) stepCost += kPartialBlockPenalty;
                const float nextCost = cur.cost + stepCost;
                if (nextCost >= searchMaxCost) continue;

                if (bestGen[nextIdx] == curGen && bestCost[nextIdx] <= nextCost + 1e-4f) continue;
                bestGen[nextIdx] = curGen;
                bestCost[nextIdx] = nextCost;
                pq.push({ nextCost, nextPos, d });
            }
        }
    }
}

LightRGB VoxelLightGrid::GetCellLight(const VoxelCoord& coord) const noexcept {
    if (auto it = m_litCells.find(coord); it != m_litCells.end()) return it->second;
    return {};
}

uint8_t VoxelLightGrid::GetFaceMask(const VoxelCoord& coord) const noexcept {
    if (auto it = m_faceMasks.find(coord); it != m_faceMasks.end()) return it->second;
    return 0u;
}

void VoxelLightGrid::CollectChangedChunks(
    const VoxelLightGrid& prev,
    const VoxelMap& map,
    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks) const {
    for (const auto& [coord, light] : m_litCells) {
        if (LightDiffers(light, prev.GetCellLight(coord))) MarkCellNeighborhoodChunks(coord, map, outChunks);
    }
    for (const auto& [coord, prevLight] : prev.m_litCells) {
        if (m_litCells.find(coord) == m_litCells.end() && LightDiffers(prevLight, {})) MarkCellNeighborhoodChunks(coord, map, outChunks);
    }
}

bool VoxelLightGrid::HasAnyLightSourceInChunks(
    const std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& chunks,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache) {

    BlockVisualCache visualCache;
    ResolvedBlockVisual scratchVis;
    for (const auto& cc : chunks) {
        const VoxelChunkOccupancy* occ = map.FindChunkOccupancy(cc);
        if (!occ || occ->count == 0) continue;
        const int baseX = cc.cx * VoxelMap::CHUNK_SIZE;
        const int baseY = cc.cy * VoxelMap::CHUNK_SIZE;
        const int baseZ = cc.cz * VoxelMap::CHUNK_SIZE;
        for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
            for (uint64_t bits = occ->bits[w]; bits != 0; bits &= (bits - 1)) {
                const int idx = static_cast<int>(w * 64) + std::countr_zero(bits);
                const VoxelCoord coord{ baseX + (idx & 15), baseY + ((idx >> 8) & 15), baseZ + ((idx >> 4) & 15) };
                const VoxelBlock* block = map.FindBlock(coord);
                if (!block) continue;
                const ResolvedBlockVisual& vis = ResolveBlockVisualRef(*block, registry, modelCache, visualCache, scratchVis);
                if ((vis.isEmissive && vis.light.intensity > 1e-4f && vis.light.range > 1e-4f) ||
                    (vis.model && !vis.model->localLights.empty() && vis.light.intensity > 1e-4f && vis.light.range > 1e-4f)) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace Core3D

