#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelLoader.h"

#include "core3d/PathUtils.h"
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <fstream>
#include <limits>
#include <vector>

namespace Core3D {

std::optional<ModelData3D> ModelLoader::Load(const std::string& filePath, std::string* outError) {
    Assimp::Importer importer;
    constexpr unsigned int kMaxVerticesPerMesh = (std::numeric_limits<unsigned short>::max)();
    importer.SetPropertyInteger(AI_CONFIG_PP_SLM_VERTEX_LIMIT, static_cast<int>(kMaxVerticesPerMesh));

    const unsigned int flags =
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices |
        aiProcess_ConvertToLeftHanded |
        aiProcess_PreTransformVertices |
        aiProcess_SplitLargeMeshes;

    const aiScene* scene = importer.ReadFile(filePath, flags);
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        const std::filesystem::path fsPath = PathUtils::PathFromUtf8(filePath);
        const std::string shortPath = PathUtils::GetShortAsciiPath(fsPath);
        if (!shortPath.empty() && shortPath != filePath) {
            scene = importer.ReadFile(shortPath, flags);
        }
        if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
            std::ifstream ifs(fsPath, std::ios::binary | std::ios::ate);
            if (ifs.is_open()) {
                const auto size = ifs.tellg();
                if (size > 0) {
                    std::vector<char> buffer(static_cast<size_t>(size));
                    ifs.seekg(0, std::ios::beg);
                    if (ifs.read(buffer.data(), size)) {
                        const std::string extHint = PathUtils::PathToUtf8(fsPath.extension());
                        scene = importer.ReadFileFromMemory(
                            buffer.data(),
                            buffer.size(),
                            flags,
                            extHint.empty() ? nullptr : extHint.c_str());
                    }
                }
            }
        }
    }
    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        if (outError) {
            *outError = importer.GetErrorString();
        }
        return std::nullopt;
    }

    ModelData3D model;
    model.sourcePath = filePath;
    if (!scene->mMeshes || scene->mNumMeshes == 0) {
        return model;
    }
    model.meshes.reserve(scene->mNumMeshes);

    for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
        const aiMesh* aiM = scene->mMeshes[m];
        if (!aiM || aiM->mNumVertices == 0 || !aiM->mVertices) {
            continue;
        }
        if (aiM->mNumVertices > kMaxVerticesPerMesh) {
            continue;
        }

        MeshData3D mesh;
        mesh.name = aiM->mName.C_Str();
        mesh.vertices.resize(aiM->mNumVertices);

        for (unsigned int v = 0; v < aiM->mNumVertices; ++v) {
            VERTEX3D& dst = mesh.vertices[v];
            dst.pos = VGet(aiM->mVertices[v].x, aiM->mVertices[v].y, aiM->mVertices[v].z);

            if (aiM->HasNormals()) {
                dst.norm = VGet(aiM->mNormals[v].x, aiM->mNormals[v].y, aiM->mNormals[v].z);
            }
            else {
                dst.norm = VGet(0.0f, 1.0f, 0.0f);
            }

            dst.dif = GetColorU8(255, 255, 255, 255);
            dst.spc = GetColorU8(0, 0, 0, 0);

            if (aiM->HasTextureCoords(0)) {
                dst.u = aiM->mTextureCoords[0][v].x;
                dst.v = aiM->mTextureCoords[0][v].y;
            }
            else {
                dst.u = 0.0f;
                dst.v = 0.0f;
            }
            dst.su = 0.0f;
            dst.sv = 0.0f;
        }

        if (aiM->HasFaces() && aiM->mFaces) {
            mesh.indices.reserve(static_cast<size_t>(aiM->mNumFaces) * 3);
            for (unsigned int f = 0; f < aiM->mNumFaces; ++f) {
                const aiFace& face = aiM->mFaces[f];
                if (face.mNumIndices == 3 && face.mIndices) {
                    const unsigned int i0 = face.mIndices[0];
                    const unsigned int i1 = face.mIndices[1];
                    const unsigned int i2 = face.mIndices[2];
                    if (i0 < aiM->mNumVertices && i1 < aiM->mNumVertices && i2 < aiM->mNumVertices) {
                        mesh.indices.push_back(static_cast<unsigned short>(i0));
                        mesh.indices.push_back(static_cast<unsigned short>(i1));
                        mesh.indices.push_back(static_cast<unsigned short>(i2));
                    }
                }
            }
        }

        if (scene->mMaterials && aiM->mMaterialIndex < scene->mNumMaterials) {
            const aiMaterial* mat = scene->mMaterials[aiM->mMaterialIndex];
            aiString texPath;
            if (mat && mat->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
                mesh.diffuseTexturePath = texPath.C_Str();
            }
        }

        model.totalVertices += mesh.vertices.size();
        model.totalTriangles += mesh.indices.size() / 3;
        model.meshes.push_back(std::move(mesh));
    }

    return model;
}

MeshData3D::~MeshData3D() {
    ReleaseGpuBuffers();
}

MeshData3D::MeshData3D(MeshData3D&& other) noexcept
    : name(std::move(other.name)),
      vertices(std::move(other.vertices)),
      indices(std::move(other.indices)),
      diffuseTexturePath(std::move(other.diffuseTexturePath)),
      faceGroup(other.faceGroup),
      gpuVertexBuf(other.gpuVertexBuf),
      gpuIndexBuf(other.gpuIndexBuf),
      gpuUploadAttempted(other.gpuUploadAttempted) {
    other.faceGroup = -1;
    other.gpuVertexBuf = -1;
    other.gpuIndexBuf = -1;
    other.gpuUploadAttempted = false;
}

MeshData3D& MeshData3D::operator=(MeshData3D&& other) noexcept {
    if (this != &other) {
        ReleaseGpuBuffers();
        name = std::move(other.name);
        vertices = std::move(other.vertices);
        indices = std::move(other.indices);
        diffuseTexturePath = std::move(other.diffuseTexturePath);
        faceGroup = other.faceGroup;
        gpuVertexBuf = other.gpuVertexBuf;
        gpuIndexBuf = other.gpuIndexBuf;
        gpuUploadAttempted = other.gpuUploadAttempted;
        other.faceGroup = -1;
        other.gpuVertexBuf = -1;
        other.gpuIndexBuf = -1;
        other.gpuUploadAttempted = false;
    }
    return *this;
}

void MeshData3D::ReleaseGpuBuffers() const {
    if (DxLib_IsInit() == TRUE) {
        if (gpuVertexBuf != -1) {
            DeleteVertexBuffer(gpuVertexBuf);
        }
        if (gpuIndexBuf != -1) {
            DeleteIndexBuffer(gpuIndexBuf);
        }
    }
    gpuVertexBuf = -1;
    gpuIndexBuf = -1;
    gpuUploadAttempted = false;
}

bool MeshData3D::EnsureGpuBuffers() const {
    if (gpuVertexBuf != -1 && gpuIndexBuf != -1) {
        return true;
    }
    if (gpuUploadAttempted || vertices.empty() || indices.size() < 3) {
        return false;
    }
    gpuUploadAttempted = true;

    const int vNum = static_cast<int>(vertices.size());
    const int iNum = static_cast<int>(indices.size());
    gpuVertexBuf = CreateVertexBuffer(vNum, DX_VERTEX_TYPE_NORMAL_3D);
    gpuIndexBuf = CreateIndexBuffer(iNum, DX_INDEX_TYPE_16BIT);
    if (gpuVertexBuf == -1 || gpuIndexBuf == -1) {
        ReleaseGpuBuffers();
        gpuUploadAttempted = true;
        return false;
    }

    SetVertexBufferData(0, vertices.data(), vNum, gpuVertexBuf);
    SetIndexBufferData(0, indices.data(), iNum, gpuIndexBuf);
    return true;
}

void ModelLoader::Draw(const ModelData3D& model, int graphHandle) {
    const auto& drawList = !model.fullMeshes.empty() ? model.fullMeshes : model.meshes;
    for (const auto& mesh : drawList) {
        if (mesh.vertices.empty() || mesh.indices.size() < 3) {
            continue;
        }
        if (mesh.EnsureGpuBuffers()) {
            DrawPolygonIndexed3D_UseVertexBuffer(
                mesh.gpuVertexBuf,
                mesh.gpuIndexBuf,
                graphHandle,
                TRUE);
        }
        else {
            DrawPolygonIndexed3D(
                mesh.vertices.data(),
                static_cast<int>(mesh.vertices.size()),
                mesh.indices.data(),
                static_cast<int>(mesh.indices.size() / 3),
                graphHandle,
                TRUE);
        }
    }
}

void ModelLoader::DrawTransformed(const ModelData3D& model, const MATRIX& worldMatrix, int graphHandle) {
    SetTransformToWorld(&worldMatrix);
    Draw(model, graphHandle);
    MATRIX ident = MGetIdent();
    SetTransformToWorld(&ident);
}

size_t ModelLoader::DrawWithFaceMask(
    const ModelData3D& model,
    uint8_t visibleLocalFaceMask,
    bool drawInterior,
    size_t& outDrawCalls,
    int graphHandle,
    int transFlag) {

    const bool allVisible = (visibleLocalFaceMask == 0x3Fu) && drawInterior;
    const auto& drawList = (allVisible && !model.fullMeshes.empty()) ? model.fullMeshes : model.meshes;
    size_t drawnTris = 0;

    for (const auto& mesh : drawList) {
        if (mesh.vertices.empty() || mesh.indices.size() < 3) {
            continue;
        }
        if (!allVisible) {
            if (mesh.faceGroup >= 0) {
                if ((visibleLocalFaceMask & (1u << mesh.faceGroup)) == 0) {
                    continue;
                }
            }
            else if (!drawInterior) {
                continue;
            }
        }

        const int triCount = static_cast<int>(mesh.indices.size() / 3);
        if (mesh.EnsureGpuBuffers()) {
            DrawPolygonIndexed3D_UseVertexBuffer(
                mesh.gpuVertexBuf,
                mesh.gpuIndexBuf,
                graphHandle,
                transFlag);
        }
        else {
            DrawPolygonIndexed3D(
                mesh.vertices.data(),
                static_cast<int>(mesh.vertices.size()),
                mesh.indices.data(),
                triCount,
                graphHandle,
                transFlag);
        }
        drawnTris += static_cast<size_t>(triCount);
        ++outDrawCalls;
    }
    return drawnTris;
}

std::string ModelLoader::GetSupportedExtensions() {
    Assimp::Importer importer;
    aiString ext;
    importer.GetExtensionList(ext);
    return std::string(ext.C_Str());
}

} // namespace Core3D
