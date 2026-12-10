#pragma once

#include "DxLib.h"
#include "core3d/GpuMeshBuffer.h"
#include <cstdint>
#include <vector>

namespace Core3D {

struct MeshData3D {
    std::vector<VERTEX3D> vertices;
    std::vector<unsigned short> indices;
    // Outer boundary face group for voxel models: 0..5 = -Z,+Z,-X,+X,+Y,-Y; -1 = interior / unpartitioned.
    int8_t faceGroup = -1;

    // Lazily uploaded GPU buffers for shared model rendering (freed automatically before DxLib_End).
    mutable GpuMeshBuffer gpuBuffer;

    MeshData3D() = default;
    ~MeshData3D() = default;
    MeshData3D(const MeshData3D&) = delete;
    MeshData3D& operator=(const MeshData3D&) = delete;
    MeshData3D(MeshData3D&&) noexcept = default;
    MeshData3D& operator=(MeshData3D&&) noexcept = default;

    void ReleaseGpuBuffers() const { gpuBuffer.Release(); }
    bool EnsureGpuBuffers() const { return gpuBuffer.EnsureUploaded(vertices, indices); }
};

struct ModelData3D {
    std::vector<MeshData3D> meshes;
    // Optional merged GPU-friendly meshes used when all 6 faces of a partitioned voxel model are visible.
    std::vector<MeshData3D> fullMeshes;
    size_t totalTriangles = 0;
    // Local-space 6-bit mask of fully opaque outer boundary planes (-Z,+Z,-X,+X,+Y,-Y).
    uint8_t opaqueFaceMask = 0;
    bool isVoxelFacePartitioned = false;
};

} // namespace Core3D
