#pragma once

#include "core3d/VoxelEditor3D.h"

namespace Core3D {

// Renders the 3D editor's Dear ImGui panels (help overlay & tool panel).
// Separated from VoxelEditor3D to keep editing logic decoupled from UI layout.
namespace VoxelEditorUI {

void RenderHudOverlay(const VoxelEditor3D& editor);

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog);

} // namespace VoxelEditorUI

} // namespace Core3D
