#pragma once

#include "core3d/ModelData.h"
#include "core3d/VoxelBlockAsset.h"

namespace Core3D {

// Compiles a VoxelBlockAsset ([0, resolution-1]^3) into a face-culled 1x1x1 DxLib ModelData3D.
namespace VoxelBlockMeshBuilder {

ModelData3D Build(const VoxelBlockAsset& asset);

} // namespace VoxelBlockMeshBuilder

} // namespace Core3D
