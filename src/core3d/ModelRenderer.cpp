#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelRenderer.h"

#include "core3d/RenderQueue3D.h"
#include "core3d/RenderUtil3D.h"
#include "core3d/VoxelFaceTable.h"

namespace Core3D {

namespace {

void DrawMesh(const MeshData3D& mesh, bool useWireframeTex, ModelDrawStats& stats) {
    if (mesh.vertices.empty() || mesh.indices.size() < 3) {
        return;
    }

    const size_t triCount = mesh.indices.size() / 3;
    if (mesh.EnsureGpuBuffers()) {
        mesh.gpuBuffer.Draw(useWireframeTex);
    }
    else {
        RenderQueue3D::DrawDynamicIndexed(mesh.vertices, mesh.indices, useWireframeTex);
    }
    stats.triangles += triCount;
    ++stats.drawCalls;
}

} // namespace

ModelDrawStats ModelRenderer::Draw(const ModelData3D& model, bool useWireframeTex) {
    ModelDrawStats stats{};
    const auto& drawList = !model.fullMeshes.empty() ? model.fullMeshes : model.meshes;
    for (const auto& mesh : drawList) {
        DrawMesh(mesh, useWireframeTex, stats);
    }
    const auto& emissiveList = !model.emissiveFullMeshes.empty() ? model.emissiveFullMeshes : model.emissiveMeshes;
    for (const auto& mesh : emissiveList) {
        DrawMesh(mesh, useWireframeTex, stats);
    }
    return stats;
}

ModelDrawStats ModelRenderer::DrawTransformed(
    const ModelData3D& model,
    const Mat4& worldMatrix,
    bool useWireframeTex) {

    ScopedWorldTransform world(worldMatrix);
    return Draw(model, useWireframeTex);
}

ModelDrawStats ModelRenderer::DrawWithFaceMask(
    const ModelData3D& model,
    uint8_t visibleLocalFaceMask,
    bool useWireframeTex,
    bool emissiveOnly) {

    ModelDrawStats stats{};
    const bool allVisible = (visibleLocalFaceMask == kAllVoxelFacesMask);
    const auto& primaryMeshes = emissiveOnly ? model.emissiveMeshes : model.meshes;
    const auto& mergedMeshes = emissiveOnly ? model.emissiveFullMeshes : model.fullMeshes;
    const auto& drawList = (allVisible && !mergedMeshes.empty()) ? mergedMeshes : primaryMeshes;

    for (const auto& mesh : drawList) {
        if (!allVisible && mesh.faceGroup >= 0 && (visibleLocalFaceMask & (1u << mesh.faceGroup)) == 0) {
            continue;
        }
        DrawMesh(mesh, useWireframeTex, stats);
    }
    return stats;
}

ModelDrawStats ModelRenderer::DrawTranslucent(
    const ModelData3D& model,
    const Mat4& worldMatrix,
    int alpha,
    bool useWireframeTex) {

    ScopedAlphaBlend blend(alpha);
    return DrawTransformed(model, worldMatrix, useWireframeTex);
}

} // namespace Core3D
