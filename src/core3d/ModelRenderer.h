#pragma once

#include "core3d/Math3D.h"
#include "core3d/ModelData.h"
#include <cstddef>
#include <cstdint>

namespace Core3D {

struct ModelDrawStats {
    size_t drawCalls = 0;
    size_t triangles = 0;
};

// Stateless 3D renderer for ModelData3D (Assimp models and face-partitioned user voxel blocks).
class ModelRenderer {
public:
    static ModelDrawStats Draw(
        const ModelData3D& model,
        bool useWireframeTex = false);

    static ModelDrawStats DrawTransformed(
        const ModelData3D& model,
        const Mat4& worldMatrix,
        bool useWireframeTex = false);

    // Draws face-partitioned voxel meshes matching visibleLocalFaceMask (and interior) using the current world matrix.
    static ModelDrawStats DrawWithFaceMask(
        const ModelData3D& model,
        uint8_t visibleLocalFaceMask,
        bool useWireframeTex = false,
        bool emissiveOnly = false);

    static ModelDrawStats DrawTranslucent(
        const ModelData3D& model,
        const Mat4& worldMatrix,
        int alpha,
        bool useWireframeTex = false);
};

} // namespace Core3D
