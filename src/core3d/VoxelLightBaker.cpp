#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelLightBaker.h"

#include "core3d/BlockVisualResolver.h"
#include "core3d/VoxelTransform.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace Core3D {
namespace VoxelLightBaker {

namespace {

// Lightweight directional shading based on face normal (no GPU directional lights needed).
float ComputeDirectionalShade(const VECTOR& n) noexcept {
    const float up = std::clamp(n.y, -1.0f, 1.0f);
    const float side = 0.06f * n.x - 0.04f * n.z;
    if (up >= 0.0f) {
        return std::clamp(0.84f + 0.16f * up + side, 0.58f, 1.0f);
    }
    return std::clamp(0.84f + 0.24f * up + side, 0.56f, 1.0f);
}

bool IntersectsSphereAABB(const VECTOR& center, float radius, const VECTOR& boxMin, const VECTOR& boxMax) noexcept {
    const float cx = std::clamp(center.x, boxMin.x, boxMax.x);
    const float cy = std::clamp(center.y, boxMin.y, boxMax.y);
    const float cz = std::clamp(center.z, boxMin.z, boxMax.z);
    const float dx = center.x - cx;
    const float dy = center.y - cy;
    const float dz = center.z - cz;
    return (dx * dx + dy * dy + dz * dz) <= (radius * radius);
}

void MarkLightRangeChunks(
    const ChunkLightSource& light,
    float invChunkWorldSize,
    const VoxelMap& map,
    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks) {

    const float r = (std::max)(light.worldRange, 0.5f);
    const int minCx = static_cast<int>(std::floor((light.worldPos.x - r) * invChunkWorldSize));
    const int maxCx = static_cast<int>(std::floor((light.worldPos.x + r) * invChunkWorldSize));
    const int minCy = static_cast<int>(std::floor((light.worldPos.y - r) * invChunkWorldSize));
    const int maxCy = static_cast<int>(std::floor((light.worldPos.y + r) * invChunkWorldSize));
    const int minCz = static_cast<int>(std::floor((light.worldPos.z - r) * invChunkWorldSize));
    const int maxCz = static_cast<int>(std::floor((light.worldPos.z + r) * invChunkWorldSize));

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cz = minCz; cz <= maxCz; ++cz) {
            for (int cx = minCx; cx <= maxCx; ++cx) {
                const VoxelChunkCoord cc{ cx, cy, cz };
                if (const auto* occ = map.FindChunkOccupancy(cc); occ && occ->count > 0) {
                    outChunks.insert(cc);
                }
            }
        }
    }
}

} // namespace

void CollectChunkLights(
    const VoxelChunkCoord& chunkCoord,
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    std::vector<ChunkLightSource>& outLights) {

    outLights.clear();
    const VoxelChunkOccupancy* occ = map.FindChunkOccupancy(chunkCoord);
    if (!occ || occ->count == 0) {
        return;
    }

    const float s = map.GetVoxelSize();
    const int baseX = chunkCoord.cx * VoxelMap::CHUNK_SIZE;
    const int baseY = chunkCoord.cy * VoxelMap::CHUNK_SIZE;
    const int baseZ = chunkCoord.cz * VoxelMap::CHUNK_SIZE;
    BlockVisualCache visualCache;

    for (size_t w = 0; w < VoxelChunkOccupancy::WORD_COUNT; ++w) {
        for (uint64_t bits = occ->bits[w]; bits != 0; bits &= (bits - 1)) {
            const int idx = static_cast<int>(w * 64) + std::countr_zero(bits);
            const VoxelCoord coord{ baseX + (idx & 15), baseY + ((idx >> 8) & 15), baseZ + ((idx >> 4) & 15) };
            const VoxelBlock* block = map.FindBlock(coord);
            if (!block) continue;

            const ResolvedBlockVisual vis = ResolveBlockVisual(*block, registry, modelCache, visualCache);
            if (vis.model && !vis.model->localLights.empty()) {
                MATRIX world = GetVoxelWorldMatrix(coord, s, block->facing, block->quarterTurn);
                if (s != 1.0f) {
                    world = MMult(MGetScale(VGet(s, s, s)), world);
                }
                const float worldRange = vis.light.range * s;
                for (const auto& emitter : vis.model->localLights) {
                    outLights.push_back({
                        VTransform(emitter.localPos, world),
                        emitter.color,
                        vis.light.intensity * emitter.intensityScale,
                        worldRange
                    });
                }
            }
            else if (vis.isEmissive) {
                outLights.push_back({
                    VoxelToWorldCenter(coord, s),
                    vis.light.color,
                    vis.light.intensity,
                    vis.light.range * s
                });
            }
        }
    }
}

void GatherLightsAffectingChunk(
    const VECTOR& chunkMin,
    const VECTOR& chunkMax,
    const ChunkLightMap& allChunkLights,
    std::vector<ChunkLightSource>& outAffecting) {

    outAffecting.clear();
    for (const auto& [cc, lights] : allChunkLights) {
        for (const auto& light : lights) {
            const float r = (std::max)(light.worldRange, 0.5f);
            if (IntersectsSphereAABB(light.worldPos, r, chunkMin, chunkMax)) {
                outAffecting.push_back(light);
            }
        }
    }
}

void CollectAffectedChunks(
    const std::vector<ChunkLightSource>& oldLights,
    const std::vector<ChunkLightSource>& newLights,
    const VoxelMap& map,
    std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks) {

    const float chunkWorldSize = static_cast<float>(VoxelMap::CHUNK_SIZE) * (std::max)(map.GetVoxelSize(), 1e-4f);
    const float invChunkWorldSize = 1.0f / chunkWorldSize;

    for (const auto& light : oldLights) {
        MarkLightRangeChunks(light, invChunkWorldSize, map, outChunks);
    }
    for (const auto& light : newLights) {
        MarkLightRangeChunks(light, invChunkWorldSize, map, outChunks);
    }
}

void BakeVertices(
    std::vector<VERTEX3D>& vertices,
    const ChunkBuildLightingParams& params) {

    if (!params.bakeLighting || vertices.empty()) {
        return;
    }

    const float ambient = 0.06f + 0.94f * std::clamp(params.ambientBrightness, 0.05f, 1.0f);
    const bool hasLights = (params.affectingLights != nullptr && !params.affectingLights->empty());

    for (VERTEX3D& v : vertices) {
        const float base = ComputeDirectionalShade(v.norm) * ambient;
        float lr = base;
        float lg = base;
        float lb = base;

        if (hasLights) {
            for (const auto& light : *params.affectingLights) {
                const float range = (std::max)(light.worldRange, 0.5f);
                const float dx = light.worldPos.x - v.pos.x;
                const float dy = light.worldPos.y - v.pos.y;
                const float dz = light.worldPos.z - v.pos.z;
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 >= range * range) {
                    continue;
                }

                const float dist = std::sqrt(d2);
                const float t = 1.0f - (dist / range);
                const float atten = t * t;

                float ndotl = 1.0f;
                if (dist > 1e-4f) {
                    const float invD = 1.0f / dist;
                    const float dot = (v.norm.x * dx + v.norm.y * dy + v.norm.z * dz) * invD;
                    ndotl = std::clamp(0.32f + 0.68f * (std::max)(dot, 0.0f), 0.32f, 1.0f);
                }

                const float weight = light.intensity * atten * ndotl;
                lr += (light.color.r / 255.0f) * weight;
                lg += (light.color.g / 255.0f) * weight;
                lb += (light.color.b / 255.0f) * weight;
            }
        }

        const float r = static_cast<float>(v.dif.r) * lr;
        const float g = static_cast<float>(v.dif.g) * lg;
        const float b = static_cast<float>(v.dif.b) * lb;
        v.dif.r = static_cast<BYTE>(std::clamp(static_cast<int>(r + 0.5f), 0, 255));
        v.dif.g = static_cast<BYTE>(std::clamp(static_cast<int>(g + 0.5f), 0, 255));
        v.dif.b = static_cast<BYTE>(std::clamp(static_cast<int>(b + 0.5f), 0, 255));
    }
}

} // namespace VoxelLightBaker
} // namespace Core3D
