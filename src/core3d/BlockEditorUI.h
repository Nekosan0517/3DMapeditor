#pragma once

#include "core3d/EditorWorkspace.h"

namespace Core3D {

// Renders the top-level mode tab bar and the Block Editor mode's ImGui panels.
namespace BlockEditorUI {

void RenderWorkspaceTabBar(EditorWorkspace& workspace, int screenWidth, float barHeight);

void RenderBlockToolsWindow(
    EditorWorkspace& workspace,
    int screenWidth,
    int screenHeight,
    float topOffsetY);

} // namespace BlockEditorUI

} // namespace Core3D
