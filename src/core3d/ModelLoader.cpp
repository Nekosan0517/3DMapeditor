#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelLoader.h"

#include "core3d/DxRenderUtil.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <cstdint>
#include <fstream>
#include <vector>

namespace Core3D {

namespace {

constexpr unsigned int kMaxVerticesPerMesh = 60000;

bool IsSceneValid(const aiScene* scene) {
    return scene && scene->mRootNode && (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) == 0;
}

const aiScene* ReadAssimpSceneWithFallback(
    Assimp::Importer& importer,
    const std::string& filePath,
    unsigned int flags) {

    const aiScene* scene = importer.ReadFile(filePath, flags);
    if (IsSceneValid(scene)) {
        return scene;
    }

    const std::filesystem::path fsPath = PathUtils::PathFromUtf8(filePath);
    const std::string shortPath = PathUtils::GetShortAsciiPath(fsPath);
    if (!shortPath.empty() && shortPath != filePath) {
        scene = importer.ReadFile(shortPath, flags);
        if (IsSceneValid(scene)) {
            return scene;
        }
    }

    std::ifstream ifs(fsPath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return nullptr;
    }
    const auto size = ifs.tellg();
    if (size <= 0) {
        return nullptr;
    }
    std::vector<char> buffer(static_cast<size_t>(size));
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(buffer.data(), size)) {
        return nullptr;
    }

    const std::string extHint = PathUtils::PathToUtf8(fsPath.extension());
    scene = importer.ReadFileFromMemory(
        buffer.data(),
        buffer.size(),
        flags,
        extHint.empty() ? nullptr : extHint.c_str());
    return IsSceneValid(scene) ? scene : nullptr;
}

VERTEX3D MakeAssimpVertex(
    const aiMesh* aiM, unsigned int v, bool hasNormals, bool hasUv,
    const COLOR_U8& dif, const COLOR_U8& spc) {
    const VECTOR pos = VGet(aiM->mVertices[v].x, aiM->mVertices[v].y, aiM->mVertices[v].z);
    const VECTOR norm = hasNormals
        ? VGet(aiM->mNormals[v].x, aiM->mNormals[v].y, aiM->mNormals[v].z)
        : VGet(0.0f, 1.0f, 0.0f);
    const float u = hasUv ? aiM->mTextureCoords[0][v].x : 0.0f;
    const float vt = hasUv ? aiM->mTextureCoords[0][v].y : 0.0f;
    return MakeVertex3D(pos, norm, dif, spc, u, vt);
}

void AppendAssimpMesh(const aiMesh* aiM, ModelData3D& outModel) {
    if (!aiM || aiM->mNumVertices == 0 || !aiM->mVertices) {
        return;
    }

    const COLOR_U8 dif = GetColorU8(255, 255, 255, 255);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 0);
    const bool hasNormals = aiM->HasNormals();
    const bool hasUv = aiM->HasTextureCoords(0);

    if (aiM->mNumVertices <= kMaxVerticesPerMesh) {
        MeshData3D mesh;
        mesh.vertices.reserve(aiM->mNumVertices);
        for (unsigned int v = 0; v < aiM->mNumVertices; ++v) {
            mesh.vertices.push_back(MakeAssimpVertex(aiM, v, hasNormals, hasUv, dif, spc));
        }
        if (aiM->HasFaces() && aiM->mFaces) {
            mesh.indices.reserve(static_cast<size_t>(aiM->mNumFaces) * 3);
            for (unsigned int f = 0; f < aiM->mNumFaces; ++f) {
                const aiFace& face = aiM->mFaces[f];
                if (face.mNumIndices == 3 && face.mIndices) {
                    const unsigned int i0 = face.mIndices[0], i1 = face.mIndices[1], i2 = face.mIndices[2];
                    if (i0 < aiM->mNumVertices && i1 < aiM->mNumVertices && i2 < aiM->mNumVertices) {
                        mesh.indices.push_back(static_cast<unsigned short>(i0));
                        mesh.indices.push_back(static_cast<unsigned short>(i1));
                        mesh.indices.push_back(static_cast<unsigned short>(i2));
                    }
                }
            }
        }
        outModel.totalTriangles += mesh.indices.size() / 3;
        outModel.meshes.push_back(std::move(mesh));
        return;
    }

    if (!aiM->HasFaces() || !aiM->mFaces) {
        return;
    }

    std::vector<uint32_t> remapGen(aiM->mNumVertices, 0);
    std::vector<unsigned short> remapIdx(aiM->mNumVertices, 0);
    uint32_t currentGen = 1;
    MeshData3D batch;

    auto flushBatch = [&]() {
        if (batch.indices.empty()) { return; }
        outModel.totalTriangles += batch.indices.size() / 3;
        outModel.meshes.push_back(std::move(batch));
        batch = MeshData3D{};
        if (++currentGen == 0) {
            std::fill(remapGen.begin(), remapGen.end(), 0u);
            currentGen = 1;
        }
    };

    for (unsigned int f = 0; f < aiM->mNumFaces; ++f) {
        const aiFace& face = aiM->mFaces[f];
        if (face.mNumIndices != 3 || !face.mIndices) { continue; }
        const unsigned int tri[3] = { face.mIndices[0], face.mIndices[1], face.mIndices[2] };
        if (tri[0] >= aiM->mNumVertices || tri[1] >= aiM->mNumVertices || tri[2] >= aiM->mNumVertices) {
            continue;
        }
        if (batch.vertices.size() + 3 > kMaxVerticesPerMesh) {
            flushBatch();
        }
        for (unsigned int idx : tri) {
            if (remapGen[idx] != currentGen) {
                remapGen[idx] = currentGen;
                remapIdx[idx] = static_cast<unsigned short>(batch.vertices.size());
                batch.vertices.push_back(MakeAssimpVertex(aiM, idx, hasNormals, hasUv, dif, spc));
            }
            batch.indices.push_back(remapIdx[idx]);
        }
    }
    flushBatch();
}

} // namespace

std::optional<ModelData3D> ModelLoader::Load(const std::string& filePath, std::string* outError) {
    Assimp::Importer importer;
    importer.SetPropertyInteger(AI_CONFIG_PP_SLM_VERTEX_LIMIT, static_cast<int>(kMaxVerticesPerMesh));

    const unsigned int flags =
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices |
        aiProcess_ConvertToLeftHanded |
        aiProcess_PreTransformVertices |
        aiProcess_SplitLargeMeshes;

    const aiScene* scene = ReadAssimpSceneWithFallback(importer, filePath, flags);
    if (!scene) {
        if (outError) {
            *outError = importer.GetErrorString();
        }
        return std::nullopt;
    }

    ModelData3D model;
    if (!scene->mMeshes || scene->mNumMeshes == 0) {
        return model;
    }
    model.meshes.reserve(scene->mNumMeshes);

    for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
        AppendAssimpMesh(scene->mMeshes[m], model);
    }

    bool firstVert = true;
    for (const auto& mesh : model.meshes) {
        for (const auto& v : mesh.vertices) {
            if (firstVert) {
                model.boundsMin = v.pos;
                model.boundsMax = v.pos;
                firstVert = false;
            }
            else {
                model.boundsMin.x = std::min(model.boundsMin.x, v.pos.x);
                model.boundsMin.y = std::min(model.boundsMin.y, v.pos.y);
                model.boundsMin.z = std::min(model.boundsMin.z, v.pos.z);
                model.boundsMax.x = std::max(model.boundsMax.x, v.pos.x);
                model.boundsMax.y = std::max(model.boundsMax.y, v.pos.y);
                model.boundsMax.z = std::max(model.boundsMax.z, v.pos.z);
            }
        }
    }
    model.hasBounds = !firstVert;
    return model;
}

} // namespace Core3D
