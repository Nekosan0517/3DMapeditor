#pragma once

#include "core3d/GpuMeshBuffer.h"
#include "core3d/Math3D.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <vector>

namespace Core3D {

struct MeshData3D {
    std::vector<Vertex3D> vertices;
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

struct LocalLightEmitter {
    Vec3 localPos{};
    ColorRGB color{ 255, 235, 190 };
    float intensityScale = 1.0f;
};

struct ModelData3D {
    std::vector<MeshData3D> meshes;
    // Optional merged GPU-friendly meshes used when all 6 faces of a partitioned voxel model are visible.
    std::vector<MeshData3D> fullMeshes;
    // Separate emissive sub-voxel meshes (drawn unlit so only emissive cells stay bright).
    std::vector<MeshData3D> emissiveMeshes;
    std::vector<MeshData3D> emissiveFullMeshes;
    // Local-space point light emitters extracted from emissive sub-voxel clusters.
    std::vector<LocalLightEmitter> localLights;
    size_t totalTriangles = 0;
    // Axis-aligned bounding box of the raw loaded model vertices (before ModelPlacementTransform).
    Vec3 boundsMin{ -0.5f, -0.5f, -0.5f };
    Vec3 boundsMax{ 0.5f, 0.5f, 0.5f };
    bool hasBounds = false;
    // Local-space 6-bit mask of fully opaque outer boundary planes (-Z,+Z,-X,+X,+Y,-Y).
    uint8_t opaqueFaceMask = 0;
    bool isVoxelFacePartitioned = false;

    bool HasEmissiveMeshes() const noexcept {
        return !emissiveMeshes.empty() || !emissiveFullMeshes.empty();
    }
};

} // namespace Core3D
