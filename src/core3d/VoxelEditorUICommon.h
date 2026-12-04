#pragma once

#include "core3d/VoxelEditor3D.h"
#include <functional>
#include <imgui.h>
#include <string>
#include <vector>

namespace Core3D {
namespace VoxelEditorUICommon {

void DrawEditorPanel(
    const char* title,
    const ImVec2& defaultPos,
    const ImVec2& defaultSize,
    ImGuiWindowFlags flags,
    const std::function<void()>& drawBody);

bool InputUtf8String(const char* label, std::string& value, const char* hint = nullptr);

// Draws a single block palette row with swatch, selectable label, and optional trailing small action button.
void DrawBlockDefinitionRow(
    int pushId,
    const BlockDefinition& def,
    bool selected,
    const std::function<void()>& onSelect,
    const char* actionLabel = nullptr,
    const std::function<void()>& onAction = nullptr);

// Groups registry indices by BlockDefinition::category into folder tree nodes and renders each row via drawRow.
void DrawCategorizedBlockGroups(
    const std::vector<BlockDefinition>& defs,
    const std::vector<size_t>& indices,
    const std::function<void(size_t defIndex, const BlockDefinition& def)>& drawRow);

void DrawCameraAndStatusHeader(VoxelEditor3D& editor);
void DrawToolAndHistorySection(VoxelEditor3D& editor);
void DrawSelectionAndClipboardSection(VoxelEditor3D& editor);
void DrawBulkFillSection(VoxelEditor3D& editor);

void RenderHudOverlay(
    const VoxelEditor3D& editor,
    float topOffsetY = 10.0f,
    bool isBlockEditorMode = false);

} // namespace VoxelEditorUICommon
} // namespace Core3D
