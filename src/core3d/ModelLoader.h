#pragma once

#include "DxLib.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

struct MeshData3D {
    std::string name;
    std::vector<VERTEX3D> vertices;
    std::vector<unsigned short> indices;
    std::string diffuseTexturePath;
    // Outer boundary face group for voxel models: 0..5 = -Z,+Z,-X,+X,+Y,-Y; -1 = interior / unpartitioned.
    int8_t faceGroup = -1;

    // Lazily uploaded GPU buffers for shared model rendering (freed automatically before DxLib_End).
    mutable int gpuVertexBuf = -1;
    mutable int gpuIndexBuf = -1;
    mutable bool gpuUploadAttempted = false;

    MeshData3D() = default;
    ~MeshData3D();
    MeshData3D(const MeshData3D&) = delete;
    MeshData3D& operator=(const MeshData3D&) = delete;
    MeshData3D(MeshData3D&& other) noexcept;
    MeshData3D& operator=(MeshData3D&& other) noexcept;

    void ReleaseGpuBuffers() const;
    bool EnsureGpuBuffers() const;
};

struct ModelData3D {
    std::string sourcePath;
    std::vector<MeshData3D> meshes;
    // Optional merged GPU-friendly meshes used when all 6 faces of a partitioned voxel model are visible.
    std::vector<MeshData3D> fullMeshes;
    size_t totalVertices = 0;
    size_t totalTriangles = 0;
    // Local-space 6-bit mask of fully opaque outer boundary planes (-Z,+Z,-X,+X,+Y,-Y).
    uint8_t opaqueFaceMask = 0;
    bool isVoxelFacePartitioned = false;
};

// Generic 3D model loader powered by Assimp (.fbx, .gltf, .glb, .obj, .dae, etc.).
class ModelLoader {
public:
    static std::optional<ModelData3D> Load(const std::string& filePath, std::string* outError = nullptr);

    // Draws loaded meshes directly via DxLib 3D polygon API.
    static void Draw(const ModelData3D& model, int graphHandle = DX_NONE_GRAPH);

    // Draws loaded meshes with a world transform matrix (position + facing/quarter-turn rotation).
    static void DrawTransformed(const ModelData3D& model, const MATRIX& worldMatrix, int graphHandle = DX_NONE_GRAPH);

    // Draws face-partitioned voxel meshes matching visibleLocalFaceMask/drawInterior using the current world matrix.
    // Returns drawn triangle count and increments outDrawCalls by issued draw calls.
    static size_t DrawWithFaceMask(
        const ModelData3D& model,
        uint8_t visibleLocalFaceMask,
        bool drawInterior,
        size_t& outDrawCalls,
        int graphHandle = DX_NONE_GRAPH,
        int transFlag = FALSE);

    // Returns Assimp supported extension list string.
    static std::string GetSupportedExtensions();
};

} // namespace Core3D
