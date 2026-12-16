#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelReplaceUI.h"

#include "core3d/BlockRegistry.h"
#include "core3d/ImGuiWidgets.h"
#include "core3d/VoxelEditor3D.h"
#include <cstdint>
#include <cstdio>
#include <imgui.h>
#include <string>
#include <utility>

namespace Core3D {
namespace VoxelReplaceUI {

namespace {

struct ReplaceUiState {
    std::string sourceBlockId;
    std::string targetBlockId;
    bool preserveOrientation = true;

    // Lightweight cache to avoid scanning the full map every frame.
    uint64_t cachedRegistryGeneration = 0;
    uint64_t cachedMapMutationVersion = 0;
    uint64_t cachedMapResetVersion = 0;
    uint64_t cachedSelectionVersion = 0;
    BlockReplaceScopeInfo cachedScope{};
    std::string cachedSourceId;
    size_t cachedMatchCount = 0;
    bool cacheValid = false;
};

std::string FormatBlockOptionLabel(const BlockDefinition& def) {
    if (def.category.empty()) {
        return def.displayName;
    }
    return "[" + def.category + "] " + def.displayName;
}

void EnsureValidBlockIds(const BlockRegistry& registry, ReplaceUiState& state) {
    const uint64_t gen = registry.GetGeneration();
    if (state.cachedRegistryGeneration == gen &&
        !state.sourceBlockId.empty() &&
        !state.targetBlockId.empty()) {
        return;
    }
    state.cachedRegistryGeneration = gen;

    const auto& defs = registry.GetAll();
    if (defs.empty()) {
        state.sourceBlockId.clear();
        state.targetBlockId.clear();
        return;
    }

    if (state.sourceBlockId.empty()) {
        state.sourceBlockId = defs[0].id;
    }
    if (state.targetBlockId.empty() || !registry.Find(state.targetBlockId)) {
        state.targetBlockId = (defs.size() > 1 && defs[0].id == state.sourceBlockId)
            ? defs[1].id
            : defs[0].id;
    }
}

void DrawBlockSelectorCombo(
    const char* comboId,
    const BlockRegistry& registry,
    std::string& selectedBlockId) {

    const BlockDefinition* currentDef = registry.Find(selectedBlockId);
    const std::string preview = currentDef
        ? FormatBlockOptionLabel(*currentDef)
        : (selectedBlockId.empty() ? "(未選択)" : selectedBlockId);

    if (currentDef) {
        char swatchId[64];
        std::snprintf(swatchId, sizeof(swatchId), "##swatch%s", comboId);
        const float swatchSize = ImGui::GetFrameHeight();
        ImGui::ColorButton(
            swatchId,
            ImGuiWidgets::ToImVec4(currentDef->color),
            ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
            ImVec2(swatchSize, swatchSize));
        ImGui::SameLine();
    }

    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo(comboId, preview.c_str())) {
        const auto& defs = registry.GetAll();
        for (size_t i = 0; i < defs.size(); ++i) {
            const BlockDefinition& def = defs[i];
            const bool isSelected = (def.id == selectedBlockId);
            ImGui::PushID(static_cast<int>(i));
            const float optSwatch = ImGui::GetTextLineHeight();
            ImGui::ColorButton(
                "##optSwatch",
                ImGuiWidgets::ToImVec4(def.color),
                ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                ImVec2(optSwatch, optSwatch));
            ImGui::SameLine();
            const std::string optionLabel = FormatBlockOptionLabel(def);
            if (ImGui::Selectable(optionLabel.c_str(), isSelected)) {
                selectedBlockId = def.id;
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
}

size_t GetCachedMatchCount(
    const VoxelEditor3D& editor,
    const BlockReplaceScopeInfo& scopeInfo,
    ReplaceUiState& state) {

    const auto& map = editor.GetMap();
    const uint64_t mutVer = map.GetMutationVersion();
    const uint64_t rstVer = map.GetResetVersion();
    const uint64_t selVer = editor.GetSelection().GetVersion();
    if (!state.cacheValid ||
        state.cachedMapMutationVersion != mutVer ||
        state.cachedMapResetVersion != rstVer ||
        state.cachedSelectionVersion != selVer ||
        !(state.cachedScope == scopeInfo) ||
        state.cachedSourceId != state.sourceBlockId) {
        state.cachedMapMutationVersion = mutVer;
        state.cachedMapResetVersion = rstVer;
        state.cachedSelectionVersion = selVer;
        state.cachedScope = scopeInfo;
        state.cachedSourceId = state.sourceBlockId;
        state.cachedMatchCount = editor.CountReplaceTargets(state.sourceBlockId);
        state.cacheValid = true;
    }
    return state.cachedMatchCount;
}

void DrawScopeSummary(const BlockReplaceScopeInfo& scopeInfo, size_t matchCount) {
    switch (scopeInfo.scope) {
        case BlockReplaceScope::FillRange:
            if (scopeInfo.bounds) {
                const auto sz = scopeInfo.bounds->GetSize();
                ImGui::Text("対象: 一括配置範囲 %dx%dx%d | 一致: %zu 個",
                    sz.x, sz.y, sz.z, matchCount);
            }
            break;
        case BlockReplaceScope::SelectionBox:
            if (scopeInfo.bounds) {
                const auto sz = scopeInfo.bounds->GetSize();
                ImGui::Text("対象: 選択範囲 %dx%dx%d | 一致: %zu 個",
                    sz.x, sz.y, sz.z, matchCount);
            }
            break;
        case BlockReplaceScope::SelectedBlocks:
            ImGui::Text("対象: 選択中 %zu 個 | 一致: %zu 個",
                scopeInfo.selectedBlockCount, matchCount);
            break;
        case BlockReplaceScope::AllMap:
            ImGui::Text("対象: マップ全体 | 一致: %zu 個", matchCount);
            break;
    }
}

} // namespace

void DrawBlockReplaceSection(VoxelEditor3D& editor) {
    if (!ImGui::CollapsingHeader("ブロック一括置換", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    static ReplaceUiState s_state;
    const BlockRegistry& registry = editor.GetRegistry();
    EnsureValidBlockIds(registry, s_state);

    const BlockReplaceScopeInfo scopeInfo = editor.ResolveReplaceScope();
    const size_t matchCount = GetCachedMatchCount(editor, scopeInfo, s_state);
    DrawScopeSummary(scopeInfo, matchCount);

    const std::string* primarySelectedBlockId = nullptr;
    if (auto primary = editor.GetSelection().GetPrimaryCoord()) {
        if (const VoxelBlock* block = editor.GetMap().FindBlock(*primary)) {
            primarySelectedBlockId = &block->blockId;
        }
    }

    ImGui::TextUnformatted("置換元:");
    ImGui::SameLine();
    if (ImGui::SmallButton("パレット##SrcPalette")) {
        const std::string cur = editor.GetSelectedBlockId();
        if (!cur.empty()) {
            s_state.sourceBlockId = cur;
        }
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(primarySelectedBlockId == nullptr || primarySelectedBlockId->empty());
    if (ImGui::SmallButton("選択中##SrcSelected") && primarySelectedBlockId) {
        s_state.sourceBlockId = *primarySelectedBlockId;
    }
    ImGui::EndDisabled();
    DrawBlockSelectorCombo("##ReplaceSource", registry, s_state.sourceBlockId);

    ImGui::TextUnformatted("置換先:");
    ImGui::SameLine();
    if (ImGui::SmallButton("パレット##DstPalette")) {
        const std::string cur = editor.GetSelectedBlockId();
        if (!cur.empty()) {
            s_state.targetBlockId = cur;
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("入替##SwapReplace")) {
        std::swap(s_state.sourceBlockId, s_state.targetBlockId);
    }
    DrawBlockSelectorCombo("##ReplaceTarget", registry, s_state.targetBlockId);

    ImGui::Checkbox("元の向きを引き継ぐ", &s_state.preserveOrientation);

    const bool sameBlock = (!s_state.sourceBlockId.empty() && s_state.sourceBlockId == s_state.targetBlockId);
    const bool canReplace = !sameBlock && matchCount > 0 && registry.Find(s_state.targetBlockId) != nullptr;
    ImGui::BeginDisabled(!canReplace);
    char buttonLabel[96];
    std::snprintf(buttonLabel, sizeof(buttonLabel), "一括置換を実行 (%zu個)##DoReplace", matchCount);
    if (ImGui::Button(buttonLabel)) {
        editor.ReplaceBlocks(s_state.sourceBlockId, s_state.targetBlockId, s_state.preserveOrientation);
        s_state.cacheValid = false;
    }
    ImGui::EndDisabled();
    if (sameBlock) {
        ImGui::SameLine();
        ImGui::TextDisabled("同一ブロック");
    }
}

} // namespace VoxelReplaceUI
} // namespace Core3D

