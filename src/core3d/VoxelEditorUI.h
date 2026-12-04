#pragma once

#include "core3d/VoxelEditor3D.h"
#include <functional>
#include <string>

namespace Core3D {

struct MapEditorUICallbacks {
    std::function<void(const std::string& blockId)> onEditUserVoxelBlock;
    std::function<void()> onCreateNewUserBlock;
    std::function<void()> onRescanUserBlocks;
    std::function<void()> onOpenUserBlocksFolder;
    size_t userVoxelCount = 0;
    size_t userModelCount = 0;
};

// Renders the map editor's Dear ImGui panels (help overlay & map tool panel).
namespace VoxelEditorUI {

void RenderHudOverlay(const VoxelEditor3D& editor, float topOffsetY = 10.0f);

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog,
    const MapEditorUICallbacks& callbacks = {},
    float topOffsetY = 10.0f);

} // namespace VoxelEditorUI

} // namespace Core3D
