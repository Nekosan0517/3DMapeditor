#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/VoxelTypes.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <imgui.h>
#include <string>
#include <vector>

namespace Core3D {
namespace ImGuiWidgets {

struct CategorizedBlockGroup {
    std::string category;
    std::string folderLabel;
    std::vector<size_t> indices;
};

struct CategorizedBlockCache {
    const BlockRegistry* registry = nullptr;
    uint64_t generation = 0;
    size_t sourceCount = 0;
    std::vector<CategorizedBlockGroup> groups;
};

struct BlockRowResult {
    bool selected = false;
    bool actionClicked = false;
};

inline ImVec4 ToImVec4(const ColorRGB& color, float alpha = 1.0f) {
    return ImVec4(
        static_cast<float>(color.r) / 255.0f,
        static_cast<float>(color.g) / 255.0f,
        static_cast<float>(color.b) / 255.0f,
        alpha);
}

// UI scaling helpers synchronized with ImGuiManager.
float GetUiScale();
float GetEffectiveLayoutScale();
float Scaled(float basePx);
ImVec2 ScaledVec2(float baseX, float baseY);
float CalcGridButtonWidth(int columns, float minWidthPx = 40.0f);

// Renders a button tinted with activeColor (and slightly brighter hover) when active is true.
bool DrawHighlightButton(
    const char* label,
    bool active,
    const ImVec4& activeColor,
    const ImVec2& size = ImVec2(0.0f, 0.0f));

void DrawEditorPanel(
    const char* title,
    const ImVec2& defaultPos,
    const ImVec2& defaultSize,
    ImGuiWindowFlags flags,
    const std::function<void()>& drawBody);

// Unified right-docked tools panel layout shared between Map Editor and Block Editor.
void DrawRightToolsPanel(
    const char* title,
    int screenWidth,
    int screenHeight,
    float topOffsetY,
    const std::function<void()>& drawBody);

bool InputUtf8String(const char* label, std::string& value, const char* hint = nullptr);

// Edits a ColorRGB via ImGui::ColorEdit3 (no alpha). Returns true if modified.
bool ColorEditRgb(const char* label, ColorRGB& color);

// Draws a single block palette row with swatch, selectable label, and optional trailing small action button.
BlockRowResult DrawBlockDefinitionRow(
    int pushId,
    const BlockDefinition& def,
    bool selected,
    const char* actionLabel = nullptr);

// Groups registry indices by BlockDefinition::category into cached folder tree nodes and draws each row.
// Deferred onAction is invoked after the loop completes so callbacks can safely mutate the registry.
void DrawCategorizedBlockGroups(
    const BlockRegistry& registry,
    const std::vector<size_t>& indices,
    CategorizedBlockCache& cache,
    const std::function<void(size_t defIndex, const BlockDefinition& def, std::string& pendingActionId)>& drawRow,
    const std::function<void(const std::string& blockId)>& onAction = nullptr);

} // namespace ImGuiWidgets
} // namespace Core3D
