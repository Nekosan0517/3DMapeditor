#pragma once

namespace Core3D {

class BlockEditorSession;
class BlockRegistry;
class VoxelEditor3D;

// Renders the Block Editor mode's ImGui tools panel and overwrite confirmation modal.
namespace BlockEditorUI {

void RenderBlockToolsWindow(
    BlockEditorSession& session,
    VoxelEditor3D& editor,
    const BlockRegistry& registry,
    int screenWidth,
    int screenHeight,
    float topOffsetY);

} // namespace BlockEditorUI

} // namespace Core3D
