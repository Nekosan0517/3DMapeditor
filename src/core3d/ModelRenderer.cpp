#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelRenderer.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelFaceTable.h"

namespace Core3D {

namespace {

void DrawMesh(const MeshData3D& mesh, int graphHandle, int transFlag, ModelDrawStats& stats) {
    if (mesh.vertices.empty() || mesh.indices.size() < 3) {
        return;
    }

    const size_t triCount = mesh.indices.size() / 3;
    if (mesh.EnsureGpuBuffers()) {
        mesh.gpuBuffer.Draw(graphHandle, transFlag);
    }
    else {
        std::vector<VERTEX3D> dxVerts;
        dxVerts.reserve(mesh.vertices.size());
        for (const Vertex3D& v : mesh.vertices) {
            dxVerts.push_back(ToDxVertex3D(v));
        }
        DrawPolygonIndexed3D(
            dxVerts.data(),
            static_cast<int>(dxVerts.size()),
            mesh.indices.data(),
            static_cast<int>(triCount),
            graphHandle,
            transFlag);
    }
    stats.triangles += triCount;
    ++stats.drawCalls;
}

} // namespace

ModelDrawStats ModelRenderer::Draw(const ModelData3D& model, int graphHandle, int transFlag) {
    ModelDrawStats stats{};
    const auto& drawList = !model.fullMeshes.empty() ? model.fullMeshes : model.meshes;
    for (const auto& mesh : drawList) {
        DrawMesh(mesh, graphHandle, transFlag, stats);
    }
    const auto& emissiveList = !model.emissiveFullMeshes.empty() ? model.emissiveFullMeshes : model.emissiveMeshes;
    for (const auto& mesh : emissiveList) {
        DrawMesh(mesh, graphHandle, transFlag, stats);
    }
    return stats;
}

ModelDrawStats ModelRenderer::DrawTransformed(
    const ModelData3D& model,
    const Mat4& worldMatrix,
    int graphHandle,
    int transFlag) {

    ScopedWorldTransform world(worldMatrix);
    return Draw(model, graphHandle, transFlag);
}

ModelDrawStats ModelRenderer::DrawWithFaceMask(
    const ModelData3D& model,
    uint8_t visibleLocalFaceMask,
    int graphHandle,
    int transFlag,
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
        DrawMesh(mesh, graphHandle, transFlag, stats);
    }
    return stats;
}

ModelDrawStats ModelRenderer::DrawTranslucent(
    const ModelData3D& model,
    const Mat4& worldMatrix,
    int alpha,
    int graphHandle) {

    ScopedBlendMode blend(DX_BLENDMODE_ALPHA, alpha);
    return DrawTransformed(model, worldMatrix, graphHandle, TRUE);
}

} // namespace Core3D
