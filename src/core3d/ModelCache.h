#pragma once

#include "core3d/ModelLoader.h"
#include <memory>
#include <string>
#include <unordered_map>

namespace Core3D {

// Shared cache for Assimp-loaded 3D models keyed by file path.
class ModelCache {
public:
    std::shared_ptr<const ModelData3D> GetOrLoad(const std::string& filePath, std::string* outError = nullptr);
    void Clear();
    size_t Size() const { return m_cache.size(); }

private:
    std::unordered_map<std::string, std::shared_ptr<ModelData3D>> m_cache;
};

} // namespace Core3D
