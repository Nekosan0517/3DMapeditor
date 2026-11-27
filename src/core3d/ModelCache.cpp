#include "core3d/ModelCache.h"

namespace Core3D {

std::shared_ptr<const ModelData3D> ModelCache::GetOrLoad(const std::string& filePath, std::string* outError) {
    if (filePath.empty()) {
        return nullptr;
    }

    auto it = m_cache.find(filePath);
    if (it != m_cache.end()) {
        return it->second;
    }

    auto loaded = ModelLoader::Load(filePath, outError);
    if (!loaded) {
        return nullptr;
    }

    auto ptr = std::make_shared<ModelData3D>(std::move(*loaded));
    m_cache[filePath] = ptr;
    return ptr;
}

void ModelCache::Clear() {
    m_cache.clear();
}

} // namespace Core3D
