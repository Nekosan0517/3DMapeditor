#pragma once

#include "core3d/VoxelEditor3D.h"
#include <functional>
#include <vector>

namespace Core3D {

// Renders the 3D editor's DxLib HUD overlay and Dear ImGui tool panel.
// Separated from VoxelEditor3D to keep editing logic decoupled from UI layout.
namespace VoxelEditorUI {

void RenderHudOverlay(const VoxelEditor3D& editor);

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog,
    const std::function<void()>& onSwitchTo2D,
    const std::function<std::vector<BlockData>()>& getLegacy2DBlocks);

} // namespace VoxelEditorUI

} // namespace Core3D
