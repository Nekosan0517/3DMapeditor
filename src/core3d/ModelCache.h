#pragma once

#include "core3d/ModelLoader.h"
#include <memory>
#include <string>
#include <unordered_map>

namespace Core3D {

// Shared cache for 3D models (Assimp external models and compiled .vblock.json voxel blocks).
class ModelCache {
public:
    std::shared_ptr<const ModelData3D> GetOrLoad(const std::string& filePath, std::string* outError = nullptr);
    void Invalidate(const std::string& filePath);
    void Clear();
    size_t Size() const { return m_cache.size(); }

private:
    std::unordered_map<std::string, std::shared_ptr<ModelData3D>> m_cache;
};

} // namespace Core3D
