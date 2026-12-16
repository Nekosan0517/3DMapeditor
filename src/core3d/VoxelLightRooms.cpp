#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelLightGrid.h"

#include "core3d/VoxelFaceTable.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Core3D {

namespace {

constexpr float kMaxChannelLight = 1.6f;
constexpr size_t kMaxEnclosedRoomCells = 65536;
constexpr float kRoomAmbientStrength = 0.55f;
constexpr float kRoomSizeFalloff = 0.12f;
constexpr float kMaxRoomAmbient = 0.45f;

inline float BlendRoomAmbientChannel(float existing, float roomAmbient) noexcept {
    return (std::min)(kMaxChannelLight, (std::max)(existing, roomAmbient) + 0.25f * (std::min)(existing, roomAmbient));
}

inline float SoftCapRoomAmbient(float raw) noexcept {
    return (raw <= 0.0f) ? 0.0f : kMaxRoomAmbient * (1.0f - std::exp(-raw / kMaxRoomAmbient));
}

} // namespace

void VoxelLightGrid::PropagateEnclosedRooms(const VoxelCoord& minBound, const VoxelCoord& maxBound) {
    auto isInside = [&](const VoxelCoord& p) -> bool {
        return p.x >= minBound.x && p.x <= maxBound.x &&
            p.y >= minBound.y && p.y <= maxBound.y &&
            p.z >= minBound.z && p.z <= maxBound.z;
    };

    std::unordered_map<VoxelCoord, uint8_t, VoxelCoordHash> cellState; // 1=enclosed, 2=escaped
    std::unordered_set<VoxelCoord, VoxelCoordHash> localVisited;
    std::vector<VoxelCoord> roomCells;
    std::queue<VoxelCoord> roomQueue;
    std::unordered_set<size_t> roomSources;

    auto exploreFromSeed = [&](const VoxelCoord& seed, size_t initialSrcIdx) {
        if (!isInside(seed) || cellState.count(seed) > 0 || GetFaceMask(seed) == kAllVoxelFacesMask) return;
        localVisited.clear();
        roomCells.clear();
        roomSources.clear();
        while (!roomQueue.empty()) roomQueue.pop();
        roomSources.insert(initialSrcIdx);
        localVisited.insert(seed);
        roomQueue.push(seed);
        bool escaped = false;

        while (!roomQueue.empty() && !escaped) {
            const VoxelCoord cur = roomQueue.front();
            roomQueue.pop();
            roomCells.push_back(cur);
            if (roomCells.size() > kMaxEnclosedRoomCells) {
                escaped = true;
                break;
            }
            if (auto sit = m_sourceIndexByPos.find(cur); sit != m_sourceIndexByPos.end()) {
                roomSources.insert(sit->second);
            }
            const uint8_t curMask = GetFaceMask(cur);

            for (int d = 0; d < 6; ++d) {
                if ((curMask & (1u << d)) != 0u) continue;
                const auto& f = kVoxelFaces[d];
                const VoxelCoord next{ cur.x + f.dx, cur.y + f.dy, cur.z + f.dz };
                if (!isInside(next)) {
                    escaped = true;
                    break;
                }
                if (auto st = cellState.find(next); st != cellState.end()) {
                    if (st->second == 2u) {
                        escaped = true;
                        break;
                    }
                    continue;
                }
                if (auto sit = m_sourceIndexByPos.find(next); sit != m_sourceIndexByPos.end()) {
                    roomSources.insert(sit->second);
                }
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
            energyR += s.color.r * w;
            energyG += s.color.g * w;
            energyB += s.color.b * w;
        }
        const float sizeScale = kRoomAmbientStrength / (1.0f + kRoomSizeFalloff * std::cbrt(static_cast<float>(roomCells.size())));
        const LightRGB roomAmb{
            SoftCapRoomAmbient(energyR * sizeScale),
            SoftCapRoomAmbient(energyG * sizeScale),
            SoftCapRoomAmbient(energyB * sizeScale)
        };
        if (roomAmb.r <= 1e-3f && roomAmb.g <= 1e-3f && roomAmb.b <= 1e-3f) return;

        for (const auto& cell : roomCells) {
            auto it = m_litCells.find(cell);
            if (it == m_litCells.end()) {
                m_litCells.emplace(cell, roomAmb);
            }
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

} // namespace Core3D

