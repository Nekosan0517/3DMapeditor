#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ImGuiWidgets.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

namespace Core3D {
namespace ImGuiWidgets {

namespace {

constexpr float kRightPanelWidth = 380.0f;
constexpr float kRightPanelMargin = 10.0f;
constexpr float kRightPanelMinHeight = 400.0f;
constexpr float kRightPanelFallbackHeight = 640.0f;

void RebuildCategorizedCache(
    const BlockRegistry& registry,
    const std::vector<size_t>& indices,
    CategorizedBlockCache& cache) {

    const auto& defs = registry.GetAll();
    std::map<std::string, std::vector<size_t>> byCategory;
    for (size_t idx : indices) {
        if (idx < defs.size()) {
            byCategory[defs[idx].category].push_back(idx);
        }
    }

    cache.groups.clear();
    cache.groups.reserve(byCategory.size());
    for (auto& [category, list] : byCategory) {
        CategorizedBlockGroup group;
        group.category = category;
        if (!category.empty()) {
            group.folderLabel = "[フォルダ] " + category;
        }
        group.indices = std::move(list);
        cache.groups.push_back(std::move(group));
    }

    cache.registry = &registry;
    cache.generation = registry.GetGeneration();
    cache.sourceCount = indices.size();
}

} // namespace

bool DrawHighlightButton(
    const char* label,
    bool active,
    const ImVec4& activeColor,
    const ImVec2& size) {

    if (active) {
        const ImVec4 hoveredColor(
            (std::min)(activeColor.x + 0.06f, 1.0f),
            (std::min)(activeColor.y + 0.06f, 1.0f),
            (std::min)(activeColor.z + 0.06f, 1.0f),
            activeColor.w);
        ImGui::PushStyleColor(ImGuiCol_Button, activeColor);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoveredColor);
    }

    const bool clicked = ImGui::Button(label, size);

    if (active) {
        ImGui::PopStyleColor(2);
    }
    return clicked;
}

void DrawEditorPanel(
    const char* title,
    const ImVec2& defaultPos,
    const ImVec2& defaultSize,
    ImGuiWindowFlags flags,
    const std::function<void()>& drawBody) {

    ImGui::SetNextWindowPos(defaultPos, ImGuiCond_FirstUseEver);
    if (defaultSize.x > 0.0f && defaultSize.y > 0.0f) {
        ImGui::SetNextWindowSize(defaultSize, ImGuiCond_FirstUseEver);
    }

    if (ImGui::Begin(title, nullptr, flags)) {
        if (drawBody) {
            drawBody();
        }
    }
    ImGui::End();
}

void DrawRightToolsPanel(
    const char* title,
    int screenWidth,
    int screenHeight,
    float topOffsetY,
    const std::function<void()>& drawBody) {

    const float panelHeight = static_cast<float>(screenHeight) - topOffsetY - kRightPanelMargin;
    const float resolvedHeight = (panelHeight > kRightPanelMinHeight) ? panelHeight : kRightPanelFallbackHeight;
    DrawEditorPanel(
        title,
        ImVec2(static_cast<float>(screenWidth) - (kRightPanelWidth + kRightPanelMargin), topOffsetY),
        ImVec2(kRightPanelWidth, resolvedHeight),
        ImGuiWindowFlags_None,
        drawBody);
}

bool InputUtf8String(const char* label, std::string& value, const char* hint) {
    char buffer[256] = {};
    const size_t copyLen = (std::min)(value.size(), sizeof(buffer) - 1);
    std::memcpy(buffer, value.data(), copyLen);
    buffer[copyLen] = '\0';

    const bool changed = hint
        ? ImGui::InputTextWithHint(label, hint, buffer, sizeof(buffer))
        : ImGui::InputText(label, buffer, sizeof(buffer));
    if (changed) {
        value = buffer;
    }
    return changed;
}

bool ColorEditRgb(const char* label, ColorRGB& color) {
    float rgb[3] = {
        static_cast<float>(color.r) / 255.0f,
        static_cast<float>(color.g) / 255.0f,
        static_cast<float>(color.b) / 255.0f
    };
    if (!ImGui::ColorEdit3(label, rgb, ImGuiColorEditFlags_NoAlpha)) {
        return false;
    }
    auto toByte = [](float v) {
        return static_cast<uint8_t>(std::clamp(static_cast<int>(v * 255.0f + 0.5f), 0, 255));
    };
    color = { toByte(rgb[0]), toByte(rgb[1]), toByte(rgb[2]) };
    return true;
}

BlockRowResult DrawBlockDefinitionRow(
    int pushId,
    const BlockDefinition& def,
    bool selected,
    const char* actionLabel) {

    BlockRowResult result{};
    const bool hasAction = (actionLabel != nullptr);
    ImGui::PushID(pushId);
    ImGui::ColorButton("##swatch", ToImVec4(def.color), ImGuiColorEditFlags_NoTooltip, ImVec2(14.0f, 14.0f));
    ImGui::SameLine();

    const bool isUserModel = (def.sourceKind == BlockSourceKind::UserModel);
    const bool isLit = (def.light.enabled || def.hasEmissiveCells);
    const BlockFootprint fp = def.footprint.Sanitized();
    const bool isMulti = !fp.IsUnit();
    char labelBuf[256];
    const char* labelPtr = def.displayName.c_str();
    if (isUserModel || isLit || isMulti) {
        char fpBuf[32] = "";
        if (isMulti) {
            std::snprintf(fpBuf, sizeof(fpBuf), " [%ux%ux%u]",
                static_cast<unsigned>(fp.x), static_cast<unsigned>(fp.y), static_cast<unsigned>(fp.z));
        }
        std::snprintf(
            labelBuf,
            sizeof(labelBuf),
            "%s%s%s%s",
            def.displayName.c_str(),
            fpBuf,
            isUserModel ? " [3D]" : "",
            isLit ? " [光]" : "");
        labelPtr = labelBuf;
    }

    const float rowWidth = hasAction ? (ImGui::GetContentRegionAvail().x - 52.0f) : 0.0f;
    if (ImGui::Selectable(labelPtr, selected, 0, ImVec2((rowWidth > 40.0f ? rowWidth : 0.0f), 0.0f))) {
        result.selected = true;
    }

    if (hasAction) {
        ImGui::SameLine();
        if (ImGui::SmallButton(actionLabel)) {
            result.actionClicked = true;
        }
    }
    ImGui::PopID();
    return result;
}

void DrawCategorizedBlockGroups(
    const BlockRegistry& registry,
    const std::vector<size_t>& indices,
    CategorizedBlockCache& cache,
    const std::function<void(size_t defIndex, const BlockDefinition& def, std::string& pendingActionId)>& drawRow,
    const std::function<void(const std::string& blockId)>& onAction) {

    const uint64_t generation = registry.GetGeneration();
    if (cache.registry != &registry ||
        cache.generation != generation ||
        cache.sourceCount != indices.size()) {
        RebuildCategorizedCache(registry, indices, cache);
    }

    std::string pendingActionId;
    const auto& defs = registry.GetAll();
    for (const auto& group : cache.groups) {
        if (group.category.empty()) {
            for (size_t idx : group.indices) {
                if (idx < defs.size()) {
                    drawRow(idx, defs[idx], pendingActionId);
                }
            }
        }
        else if (ImGui::TreeNodeEx(group.folderLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            for (size_t idx : group.indices) {
                if (idx < defs.size()) {
                    drawRow(idx, defs[idx], pendingActionId);
                }
            }
            ImGui::TreePop();
        }
    }
    if (!pendingActionId.empty() && onAction) {
        onAction(pendingActionId);
    }
}

} // namespace ImGuiWidgets
} // namespace Core3D
