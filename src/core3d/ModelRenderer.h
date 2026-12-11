#pragma once

#include "DxLib.h"
#include "core3d/ModelData.h"
#include <cstddef>
#include <cstdint>

namespace Core3D {

struct ModelDrawStats {
    size_t drawCalls = 0;
    size_t triangles = 0;
};

// Stateless DxLib renderer for ModelData3D (Assimp models and face-partitioned user voxel blocks).
class ModelRenderer {
public:
    static ModelDrawStats Draw(
        const ModelData3D& model,
        int graphHandle = DX_NONE_GRAPH,
        int transFlag = TRUE);

    static ModelDrawStats DrawTransformed(
        const ModelData3D& model,
        const MATRIX& worldMatrix,
        int graphHandle = DX_NONE_GRAPH,
        int transFlag = TRUE);

    // Draws face-partitioned voxel meshes matching visibleLocalFaceMask (and interior) using the current world matrix.
    static ModelDrawStats DrawWithFaceMask(
        const ModelData3D& model,
        uint8_t visibleLocalFaceMask,
        int graphHandle = DX_NONE_GRAPH,
        int transFlag = FALSE,
        bool emissiveOnly = false);

    static ModelDrawStats DrawTranslucent(
        const ModelData3D& model,
        const MATRIX& worldMatrix,
        int alpha,
        int graphHandle = DX_NONE_GRAPH);
};

} // namespace Core3D
