#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Core3D {

struct LightRGB {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct GridLightSource {
    VoxelCoord coord{};
    LightRGB color{ 1.0f, 1.0f, 1.0f };
    float intensity = 1.0f;
    float range = 6.0f;
};

// Wall-occluded 3D voxel light grid matching 3DUpGame's propagation model
// (face-mask occluded Dijkstra + 3D DDA LOS + enclosed-room indirect ambient).
class VoxelLightGrid {
public:
    void Clear();

    // Builds light sources and (when computePropagation is true) propagates occluded block light.
    void Build(
        const VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache,
        bool computePropagation);

    LightRGB GetCellLight(const VoxelCoord& coord) const noexcept;
    uint8_t GetFaceMask(const VoxelCoord& coord) const noexcept;

    // Collects all existing chunks whose vertices are affected by cell light changes since prev.
    void CollectChangedChunks(
        const VoxelLightGrid& prev,
        const VoxelMap& map,
        std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& outChunks) const;

    size_t GetSourceCount() const noexcept { return m_sources.size(); }
    bool HasLitCells() const noexcept { return !m_litCells.empty(); }

    // Fast check whether any block inside the specified chunks emits light.
    static bool HasAnyLightSourceInChunks(
        const std::unordered_set<VoxelChunkCoord, VoxelChunkCoordHash>& chunks,
        const VoxelMap& map,
        const BlockRegistry& registry,
        ModelCache& modelCache);

private:
    void PropagateDirectAndIndirect();
    void PropagateEnclosedRooms(const VoxelCoord& minBound, const VoxelCoord& maxBound);

    std::unordered_map<VoxelCoord, uint8_t, VoxelCoordHash> m_faceMasks;
    std::unordered_map<VoxelCoord, size_t, VoxelCoordHash> m_sourceIndexByPos;
    std::vector<GridLightSource> m_sources;
    std::unordered_map<VoxelCoord, LightRGB, VoxelCoordHash> m_litCells;
};

} // namespace Core3D
