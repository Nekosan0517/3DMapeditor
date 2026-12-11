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
        if (!vis.isUserVoxel && vis.model) {
            vis.localMatrix = ModelPlacement::BuildLocalMatrix(vis.modelTransform);
        }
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

const ResolvedBlockVisual& ResolveBlockVisualRef(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    BlockVisualCache& cache,
    ResolvedBlockVisual& scratch) {

    if (block.useCustomColor) {
        scratch = ResolvedBlockVisual{};
        scratch.solidColor = block.customColor;
        if (block.isEmissive) {
            scratch.isEmissive = true;
            scratch.light.enabled = true;
            scratch.light.color = block.customColor;
            scratch.light.intensity = 1.2f;
            scratch.light.range = 6.0f;
        }
        return scratch;
    }
    if (!block.modelPath.empty()) {
        if (auto m = modelCache.GetOrLoad(block.modelPath)) {
            const BlockDefinition* def = registry.Find(block.blockId);
            scratch = ResolvedBlockVisual{};
            scratch.isOpaqueSolidCube = false;
            scratch.model = std::move(m);
            scratch.isUserVoxel = (def && def->sourceKind == BlockSourceKind::UserVoxel);
            if (def) {
                scratch.light = SanitizeBlockLightSpec(def->light);
                if (def->light.enabled) {
                    scratch.isEmissive = true;
                }
                scratch.modelTransform = def->modelTransform;
                if (!scratch.isUserVoxel) {
                    scratch.localMatrix = ModelPlacement::BuildLocalMatrix(scratch.modelTransform);
                }
            }
            scratch.localOpaqueFaceMask = scratch.isUserVoxel ? scratch.model->opaqueFaceMask : 0u;
            return scratch;
        }
    }
    return ResolveByBlockId(block.blockId, registry, modelCache, cache);
}

ResolvedBlockVisual ResolveBlockVisual(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    BlockVisualCache& cache) {

    ResolvedBlockVisual scratch;
    return ResolveBlockVisualRef(block, registry, modelCache, cache, scratch);
}

} // namespace Core3D
