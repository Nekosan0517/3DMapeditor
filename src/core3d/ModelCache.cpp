#include "core3d/ModelCache.h"

#include "core3d/ModelLoader.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelBlockAsset.h"
#include "core3d/VoxelBlockMeshBuilder.h"

namespace Core3D {

std::shared_ptr<const ModelData3D> ModelCache::GetOrLoad(const std::string& filePath, std::string* outError) {
    if (filePath.empty()) {
        return nullptr;
    }

    auto it = m_cache.find(filePath);
    if (it != m_cache.end()) {
        return it->second;
    }

    const std::filesystem::path fsPath = PathUtils::PathFromUtf8(filePath);
    if (VoxelBlockAssetIO::IsVoxelBlockFile(fsPath)) {
        VoxelBlockAsset asset;
        if (!VoxelBlockAssetIO::LoadFromJson(fsPath, asset, outError)) {
            m_cache[filePath] = nullptr; // Negative cache avoids 60fps disk retry until invalidated
            return nullptr;
        }
        auto ptr = std::make_shared<ModelData3D>(VoxelBlockMeshBuilder::Build(asset));
        m_cache[filePath] = ptr;
        return ptr;
    }

    auto loaded = ModelLoader::Load(filePath, outError);
    if (!loaded) {
        m_cache[filePath] = nullptr; // Negative cache avoids 60fps disk retry until invalidated
        return nullptr;
    }

    auto ptr = std::make_shared<ModelData3D>(std::move(*loaded));
    m_cache[filePath] = ptr;
    return ptr;
}

void ModelCache::Invalidate(const std::string& filePath) {
    if (m_cache.erase(filePath) > 0) {
        ++m_version;
    }
}

void ModelCache::Clear() {
    if (!m_cache.empty()) {
        m_cache.clear();
        ++m_version;
    }
}

} // namespace Core3D
