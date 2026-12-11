#pragma once

#include "core3d/VoxelEditor3D.h"
#include <functional>
#include <string>

namespace Core3D {

struct MapEditorUICallbacks {
    std::function<void(const std::string& blockId)> onEditUserVoxelBlock;
    std::function<void()> onCreateNewUserBlock;
    std::function<void(const std::string& filePath)> onImportModelFile;
    std::function<void(const std::string& blockId)> onAdjustModelBlock;
    size_t userVoxelCount = 0;
    size_t userModelCount = 0;
};

// Renders the map editor's Dear ImGui tools panel.
namespace VoxelEditorUI {

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog,
    const MapEditorUICallbacks& callbacks = {},
    float topOffsetY = 10.0f);

} // namespace VoxelEditorUI

} // namespace Core3D
