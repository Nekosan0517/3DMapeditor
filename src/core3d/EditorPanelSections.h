#pragma once

namespace Core3D {

class VoxelEditor3D;

// Reusable ImGui tool-panel sections shared between Map Editor and Block Editor.
namespace EditorPanelSections {

void DrawCameraAndStatusHeader(VoxelEditor3D& editor);
void DrawToolAndHistorySection(VoxelEditor3D& editor);
void DrawSelectionAndClipboardSection(VoxelEditor3D& editor);
void DrawBulkFillSection(VoxelEditor3D& editor);
void DrawCommonDisplayToggles(VoxelEditor3D& editor, bool showOrientationOption);
void DrawLightingControls(VoxelEditor3D& editor);

} // namespace EditorPanelSections

} // namespace Core3D
