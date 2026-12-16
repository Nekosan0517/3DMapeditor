#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "core3d/RenderQueue3D.h"

namespace Core3D {

namespace {

DynamicMeshBatch& GetSharedScratchBatch() {
    static DynamicMeshBatch s_batch;
    return s_batch;
}

} // namespace

DynamicMeshBatch& VoxelRenderer3D::GetScratchBatch() {
    return GetSharedScratchBatch();
}

void VoxelRenderer3D::Begin3DPass(const Camera3D& camera, float ambientBrightness) {
    RenderQueue3D::BeginScene(camera, ambientBrightness);
}

void VoxelRenderer3D::End3DPass() {
    RenderQueue3D::EndScene();
}

void VoxelRenderer3D::Shutdown() {
    GetSharedScratchBatch().ReleaseMemory();
    RenderQueue3D::Shutdown();
}

VoxelRenderStats VoxelRenderer3D::DrawVoxelMap(
    const Camera3D& camera,
    VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    VoxelChunkRenderCache& chunkCache,
    const VoxelMapRenderOptions& options) {

    VoxelRenderStats stats{};
    const LightingDisplayMode effectiveMode = options.forceAllEmissive
        ? LightingDisplayMode::EmissiveOnly
        : options.lightingMode;
    chunkCache.Sync(map, registry, modelCache, effectiveMode, options.ambientBrightness);
    chunkCache.Draw(camera, options.showWireframe, options.showOrientationIndicators, effectiveMode, stats, options.forceAllEmissive);
    return stats;
}

} // namespace Core3D
