#pragma once

#include "core3d/VoxelEditorTypes.h"

namespace Core3D {

class EditorWorkspace;

// Top-level UI coordinator rendering the workspace tab bar, HUD, and active mode panels.
namespace WorkspaceUI {

void Render(
    EditorWorkspace& workspace,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog);

} // namespace WorkspaceUI

} // namespace Core3D
