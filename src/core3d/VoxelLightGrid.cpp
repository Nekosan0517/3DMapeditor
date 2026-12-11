#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelLightGrid.h"

#include "core3d/BlockVisualResolver.h"
#include "core3d/VoxelFaceTable.h"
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

constexpr size_t kMaxEnclosedRoomCells = 65536;
constexpr float kRoomAmbientStrength = 0.55f;
constexpr float kRoomSizeFalloff = 0.12f;
constexpr float kMaxRoomAmbient = 0.45f;

inline float BlendChannel(float existing, float incoming) noexcept {
    return (std::min)(kMaxChannelLight, (std::max)(existing, incoming) + 0.15f * (std::min)(existing, incoming));
}

inline float BlendRoomAmbientChannel(float existing, float roomAmbient) noexcept {
    return (std::min)(kMaxChannelLight, (std::max)(existing, roomAmbient) + 0.25f * (std::min)(existing, roomAmbient));
}

inline float SoftCapRoomAmbient(float raw) noexcept {
    return (raw <= 0.0f) ? 0.0f : kMaxRoomAmbient * (1.0f - std::exp(-raw / kMaxRoomAmbient));
}

inline int FloorDivChunk(int coord) noexcept {
    constexpr int kSize = VoxelMap::CHUNK_SIZE;
    return (coord >= 0) ? (coord / kSize) : ((coord - kSize + 1) / kSize);
}

inline bool LightDiffers(const LightRGB& a, const LightRGB& b) noexcept {
    return std::abs(a.r - b.r) > 1e-3f || std::abs(a.g - b.g) > 1e-3f || std::abs(a.b - b.b) > 1e-3f;
}

void MarkCellNeighborhoodChunks(
    const VoxelCoord& c,
    const VoxelMap& map,
    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks) {
    const int minCx = FloorDivChunk(c.x - 1), maxCx = FloorDivChunk(c.x + 1);
    const int minCy = FloorDivChunk(c.y - 1), maxCy = FloorDivChunk(c.y + 1);
    const int minCz = FloorDivChunk(c.z - 1), maxCz = FloorDivChunk(c.z + 1);
    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cz = minCz; cz <= maxCz; ++cz) {
            for (int cx = minCx; cx <= maxCx; ++cx) {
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

                const ResolvedBlockVisual vis = ResolveBlockVisual(*block, registry, modelCache, visualCache);
                if (computePropagation) {
                    const uint8_t worldMask = RotateFaceMaskToWorld(vis.localOpaqueFaceMask, block->facing, block->quarterTurn);
                    if (worldMask != 0u) m_faceMasks.emplace(coord, worldMask);
                    minBound.x = (std::min)(minBound.x, coord.x); maxBound.x = (std::max)(maxBound.x, coord.x);
                    minBound.y = (std::min)(minBound.y, coord.y); maxBound.y = (std::max)(maxBound.y, coord.y);
                    minBound.z = (std::min)(minBound.z, coord.z); maxBound.z = (std::max)(maxBound.z, coord.z);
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

    std::unordered_map<VoxelCoord, float, VoxelCoordHash> bestCost;
    std::priority_queue<SearchNode, std::vector<SearchNode>, std::greater<SearchNode>> pq;

    for (const auto& src : m_sources) {
        bestCost.clear();
        while (!pq.empty()) pq.pop();

        const float searchMaxCost = src.range * 1.5f;
        bestCost[src.coord] = 0.0f;
        pq.push({ 0.0f, src.coord, -1 });

        while (!pq.empty()) {
            const SearchNode cur = pq.top();
            pq.pop();
            if (auto it = bestCost.find(cur.pos); it != bestCost.end() && cur.cost > it->second + 1e-4f) continue;

            const bool isOrigin = (cur.cost <= 1e-4f);
            float atten = 0.0f;
            if (isOrigin) {
                atten = 1.0f;
            }
            else if (hasLineOfSight(src.coord, cur.pos)) {
                const float dx = static_cast<float>(cur.pos.x - src.coord.x);
                const float dy = static_cast<float>(cur.pos.y - src.coord.y);
                const float dz = static_cast<float>(cur.pos.z - src.coord.z);
                const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (dist < src.range) {
                    const float t = (std::max)(0.0f, 1.0f - dist / src.range);
                    atten = 0.70f * (t * t) + 0.30f * t;
                }
            }
            else if (cur.cost < src.range) {
                const float t = (std::max)(0.0f, 1.0f - cur.cost / src.range);
                atten = (t * t) * kIndirectLightScale;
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
                const uint8_t nextMask = GetFaceMask(nextPos);
                if (nextMask == kAllVoxelFacesMask || (nextMask & (1u << (d ^ 1))) != 0u) continue;

                float stepCost = 1.0f;
                if (cur.lastDir >= 0 && cur.lastDir != d) stepCost += kTurnPenalty;
                if (nextMask != 0u) stepCost += kPartialBlockPenalty;
                const float nextCost = cur.cost + stepCost;
                if (nextCost >= searchMaxCost) continue;

                if (auto nit = bestCost.find(nextPos); nit != bestCost.end() && nit->second <= nextCost + 1e-4f) continue;
                bestCost[nextPos] = nextCost;
                pq.push({ nextCost, nextPos, d });
            }
        }
    }
}

void VoxelLightGrid::PropagateEnclosedRooms(const VoxelCoord& minBound, const VoxelCoord& maxBound) {
    auto isInside = [&](const VoxelCoord& p) -> bool {
        return p.x >= minBound.x && p.x <= maxBound.x && p.y >= minBound.y && p.y <= maxBound.y && p.z >= minBound.z && p.z <= maxBound.z;
    };

    std::unordered_map<VoxelCoord, uint8_t, VoxelCoordHash> cellState; // 1=enclosed, 2=escaped
    std::unordered_set<VoxelCoord, VoxelCoordHash> localVisited;
    std::vector<VoxelCoord> roomCells;
    std::queue<VoxelCoord> roomQueue;
    std::unordered_set<size_t> roomSources;

    auto exploreFromSeed = [&](const VoxelCoord& seed, size_t initialSrcIdx) {
        if (!isInside(seed) || cellState.count(seed) > 0 || GetFaceMask(seed) == kAllVoxelFacesMask) return;
        localVisited.clear(); roomCells.clear(); roomSources.clear();
        while (!roomQueue.empty()) roomQueue.pop();
        roomSources.insert(initialSrcIdx); localVisited.insert(seed); roomQueue.push(seed);
        bool escaped = false;

        while (!roomQueue.empty() && !escaped) {
            const VoxelCoord cur = roomQueue.front(); roomQueue.pop();
            roomCells.push_back(cur);
            if (roomCells.size() > kMaxEnclosedRoomCells) { escaped = true; break; }
            if (auto sit = m_sourceIndexByPos.find(cur); sit != m_sourceIndexByPos.end()) roomSources.insert(sit->second);
            const uint8_t curMask = GetFaceMask(cur);

            for (int d = 0; d < 6; ++d) {
                if ((curMask & (1u << d)) != 0u) continue;
                const auto& f = kVoxelFaces[d];
                const VoxelCoord next{ cur.x + f.dx, cur.y + f.dy, cur.z + f.dz };
                if (!isInside(next)) { escaped = true; break; }
                if (auto st = cellState.find(next); st != cellState.end()) {
                    if (st->second == 2u) { escaped = true; break; }
                    continue;
                }
                if (auto sit = m_sourceIndexByPos.find(next); sit != m_sourceIndexByPos.end()) roomSources.insert(sit->second);
                const uint8_t nextMask = GetFaceMask(next);
                if (nextMask == kAllVoxelFacesMask || (nextMask & (1u << (d ^ 1))) != 0u) continue;
                if (localVisited.insert(next).second) roomQueue.push(next);
            }
        }

        const uint8_t finalState = escaped ? 2u : 1u;
        for (const auto& cell : roomCells) cellState[cell] = finalState;
        if (escaped || roomCells.empty() || roomSources.empty()) return;

        float energyR = 0.0f, energyG = 0.0f, energyB = 0.0f;
        for (size_t sIdx : roomSources) {
            const auto& s = m_sources[sIdx];
            const float w = s.intensity * std::sqrt((std::max)(s.range, 1.0f) / 6.0f);
            energyR += s.color.r * w; energyG += s.color.g * w; energyB += s.color.b * w;
        }
        const float sizeScale = kRoomAmbientStrength / (1.0f + kRoomSizeFalloff * std::cbrt(static_cast<float>(roomCells.size())));
        const LightRGB roomAmb{ SoftCapRoomAmbient(energyR * sizeScale), SoftCapRoomAmbient(energyG * sizeScale), SoftCapRoomAmbient(energyB * sizeScale) };
        if (roomAmb.r <= 1e-3f && roomAmb.g <= 1e-3f && roomAmb.b <= 1e-3f) return;

        for (const auto& cell : roomCells) {
            auto it = m_litCells.find(cell);
            if (it == m_litCells.end()) m_litCells.emplace(cell, roomAmb);
            else {
                it->second.r = BlendRoomAmbientChannel(it->second.r, roomAmb.r);
                it->second.g = BlendRoomAmbientChannel(it->second.g, roomAmb.g);
                it->second.b = BlendRoomAmbientChannel(it->second.b, roomAmb.b);
            }
        }
    };

    for (size_t i = 0; i < m_sources.size(); ++i) {
        const VoxelCoord& origin = m_sources[i].coord;
        if (GetFaceMask(origin) != kAllVoxelFacesMask) exploreFromSeed(origin, i);
        for (int d = 0; d < 6; ++d) {
            const auto& f = kVoxelFaces[d];
            const VoxelCoord nb{ origin.x + f.dx, origin.y + f.dy, origin.z + f.dz };
            const uint8_t nMask = GetFaceMask(nb);
            if (nMask == kAllVoxelFacesMask || (nMask & (1u << (d ^ 1))) != 0u) continue;
            exploreFromSeed(nb, i);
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

} // namespace Core3D

