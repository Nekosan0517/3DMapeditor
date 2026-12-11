#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/BlockVisualResolver.h"

namespace Core3D {

namespace {

const ResolvedBlockVisual& ResolveByBlockId(
    const std::string& blockId,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    BlockVisualCache& cache) {

    if (auto it = cache.find(blockId); it != cache.end()) {
        return it->second;
    }

    ResolvedBlockVisual vis;
    const BlockDefinition* def = registry.Find(blockId);
    if (def && !def->defaultModelPath.empty()) {
        vis.model = modelCache.GetOrLoad(def->defaultModelPath);
    }
    if (vis.model) {
        vis.isOpaqueSolidCube = false;
        vis.isUserVoxel = (def && def->sourceKind == BlockSourceKind::UserVoxel);
        vis.localOpaqueFaceMask = vis.isUserVoxel ? vis.model->opaqueFaceMask : 0u;
    }
    else {
        vis.solidColor = def ? def->color : ColorRGB{ 180, 180, 180 };
        vis.localOpaqueFaceMask = kAllVoxelFacesMask;
    }
    if (def) {
        vis.light = SanitizeBlockLightSpec(def->light);
        if (def->light.enabled) {
            vis.isEmissive = true;
        }
        vis.modelTransform = def->modelTransform;
    }
    return cache.emplace(blockId, std::move(vis)).first->second;
}

} // namespace

ColorRGB ResolveBlockColor(const VoxelBlock& block, const BlockRegistry& registry, ColorRGB fallback) {
    if (block.useCustomColor) {
        return block.customColor;
    }
    if (const BlockDefinition* def = registry.Find(block.blockId)) {
        return def->color;
    }
    return fallback;
}

std::string ResolveBlockModelPath(const VoxelBlock& block, const BlockRegistry& registry) {
    if (block.useCustomColor) {
        return {};
    }
    if (!block.modelPath.empty()) {
        return block.modelPath;
    }
    if (const BlockDefinition* def = registry.Find(block.blockId)) {
        return def->defaultModelPath;
    }
    return {};
}

ResolvedBlockVisual ResolveBlockVisual(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    BlockVisualCache& cache) {

    if (block.useCustomColor) {
        ResolvedBlockVisual vis;
        vis.solidColor = block.customColor;
        if (block.isEmissive) {
            vis.isEmissive = true;
            vis.light.enabled = true;
            vis.light.color = block.customColor;
            vis.light.intensity = 1.2f;
            vis.light.range = 6.0f;
        }
        return vis;
    }
    if (!block.modelPath.empty()) {
        if (auto m = modelCache.GetOrLoad(block.modelPath)) {
            const BlockDefinition* def = registry.Find(block.blockId);
            ResolvedBlockVisual vis;
            vis.isOpaqueSolidCube = false;
            vis.model = std::move(m);
            vis.isUserVoxel = (def && def->sourceKind == BlockSourceKind::UserVoxel);
            if (def) {
                vis.light = SanitizeBlockLightSpec(def->light);
                if (def->light.enabled) {
                    vis.isEmissive = true;
                }
                vis.modelTransform = def->modelTransform;
            }
            vis.localOpaqueFaceMask = vis.isUserVoxel ? vis.model->opaqueFaceMask : 0u;
            return vis;
        }
    }
    return ResolveByBlockId(block.blockId, registry, modelCache, cache);
}

} // namespace Core3D
