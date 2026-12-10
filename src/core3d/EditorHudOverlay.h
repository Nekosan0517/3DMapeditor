#pragma once

namespace Core3D {

class VoxelEditor3D;

// Mode-agnostic HUD help and runtime statistics overlay.
namespace EditorHudOverlay {

struct HudOverlayConfig {
    const char* title = "";
    const char* primaryHelpLine = "";
    const char* secondaryHelpLine = "";
};

void RenderHudOverlay(
    const VoxelEditor3D& editor,
    float topOffsetY,
    const HudOverlayConfig& config);

} // namespace EditorHudOverlay

} // namespace Core3D
