#pragma once

#include "DxLib.h"
#include <optional>
#include <string>
#include <vector>

namespace Core3D {

struct MeshData3D {
    std::string name;
    std::vector<VERTEX3D> vertices;
    std::vector<unsigned short> indices;
    std::string diffuseTexturePath;

    // Lazily uploaded GPU buffers for external model rendering (freed automatically before DxLib_End).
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
    size_t totalVertices = 0;
    size_t totalTriangles = 0;
};

// Generic 3D model loader powered by Assimp (.fbx, .gltf, .glb, .obj, .dae, etc.).
class ModelLoader {
public:
    static std::optional<ModelData3D> Load(const std::string& filePath, std::string* outError = nullptr);

    // Draws loaded meshes directly via DxLib 3D polygon API.
    static void Draw(const ModelData3D& model, int graphHandle = DX_NONE_GRAPH);

    // Draws loaded meshes with a world transform matrix (position + facing/quarter-turn rotation).
    static void DrawTransformed(const ModelData3D& model, const MATRIX& worldMatrix, int graphHandle = DX_NONE_GRAPH);

    // Returns Assimp supported extension list string.
    static std::string GetSupportedExtensions();
};

} // namespace Core3D
