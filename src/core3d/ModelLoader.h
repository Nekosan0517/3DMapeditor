#pragma once

#include "core3d/ModelData.h"
#include <optional>
#include <string>

namespace Core3D {

// Generic 3D model loader powered by Assimp (.fbx, .gltf, .glb, .obj, .dae, etc.).
class ModelLoader {
public:
    static std::optional<ModelData3D> Load(const std::string& filePath, std::string* outError = nullptr);
};

} // namespace Core3D
