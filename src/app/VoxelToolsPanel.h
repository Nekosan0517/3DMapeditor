#pragma once
#include "core3d/ModelLoader.h"
#include "core3d/VoxelMap.h"
#include "core3d/VoxelTypes.h"
#include <optional>
#include <string>

struct StatusMessage;

// ImGui「3D Voxel Editor Tools」パネルが保持する状態
struct VoxelToolsState {
    Core3D::VoxelMap voxelMap;
    Core3D::BlockFacing placementFacing = Core3D::BlockFacing::North;
    Core3D::BlockQuarterTurn placementTurn = Core3D::BlockQuarterTurn::Deg0;
    std::optional<Core3D::ModelData3D> previewModel;
    std::string modelLoadStatus = "No model loaded";
};

// 3D ツールパネル（向き/回転、2D→3D 変換、JSON 保存/読込、Assimp モデル読込）を描画する。
// ImGuiManager::BeginFrame() と EndFrameAndRender() の間で毎フレーム呼ぶこと。
namespace VoxelToolsPanel {
void Draw(int screenWidth, VoxelToolsState& state, StatusMessage& status);
}
