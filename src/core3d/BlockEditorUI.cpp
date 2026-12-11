#include "core3d/BlockEditorUI.h"

#include "core3d/BlockEditorSession.h"
#include "core3d/BlockRegistry.h"
#include "core3d/EditorPanelSections.h"
#include "core3d/ImGuiWidgets.h"
#include "core3d/VoxelEditor3D.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <imgui.h>
#include <string>
#include <vector>

namespace Core3D {
namespace BlockEditorUI {

namespace {

constexpr ImVec4 kActiveResolutionColor(0.22f, 0.52f, 0.85f, 1.0f);
constexpr ImVec4 kSaveButtonColor(0.18f, 0.56f, 0.34f, 1.0f);
constexpr ImVec4 kOverwriteButtonColor(0.75f, 0.28f, 0.22f, 1.0f);

struct BlockEditorRegistryCache {
    const BlockRegistry* registry = nullptr;
    uint64_t generation = 0;
    std::vector<std::string> existingCategories;
    std::vector<size_t> userVoxelIndices;
    ImGuiWidgets::CategorizedBlockCache userVoxelGroups;
};

void SyncRegistryCache(const BlockRegistry& registry, BlockEditorRegistryCache& cache) {
    const uint64_t generation = registry.GetGeneration();
    if (cache.registry == &registry && cache.generation == generation) {
        return;
    }
    cache.existingCategories = registry.GetExistingCategories();
    cache.userVoxelIndices.clear();
    const auto& defs = registry.GetAll();
    for (size_t i = 0; i < defs.size(); ++i) {
        if (defs[i].sourceKind == BlockSourceKind::UserVoxel) {
            cache.userVoxelIndices.push_back(i);
        }
    }
    cache.registry = &registry;
    cache.generation = generation;
}

void DrawBlockRegistrationSection(
    BlockEditorSession& session,
    const VoxelEditor3D& editor,
    const BlockEditorRegistryCache& cache) {
    if (!ImGui::CollapsingHeader("ブロック登録・保存", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    const bool editing = session.IsEditingExistingBlock();
    ImGui::TextColored(
        editing ? ImVec4(0.55f, 0.90f, 0.65f, 1.0f) : ImVec4(0.65f, 0.85f, 1.0f, 1.0f),
        editing ? "編集中: 既存ブロックを更新" : "新規ブロックを作成中");

    ImGuiWidgets::InputUtf8String("ブロック名", session.BlockName(), "例: 木のイス");
    ImGuiWidgets::InputUtf8String("フォルダ名", session.BlockCategory(), "空欄=直下 / 例: 家具");

    if (!cache.existingCategories.empty()) {
        const char* preview = session.BlockCategory().empty() ? "(直下)" : session.BlockCategory().c_str();
        if (ImGui::BeginCombo("既存フォルダから選択", preview)) {
            if (ImGui::Selectable("(直下)", session.BlockCategory().empty())) {
                session.BlockCategory().clear();
            }
            for (const auto& cat : cache.existingCategories) {
                if (ImGui::Selectable(cat.c_str(), session.BlockCategory() == cat)) {
                    session.BlockCategory() = cat;
                }
            }
            ImGui::EndCombo();
        }
    }

    const int currentRes = session.GetResolution();
    ImGui::Text("解像度: %s", BlockEditorSession::FormatResolutionLabel(currentRes).c_str());
    constexpr std::array<int, 3> kResolutions = { 8, 16, 32 };
    for (size_t i = 0; i < kResolutions.size(); ++i) {
        if (i > 0) ImGui::SameLine();
        const int res = kResolutions[i];
        const std::string resLabel = BlockEditorSession::FormatResolutionLabel(res);
        if (ImGuiWidgets::DrawHighlightButton(resLabel.c_str(), currentRes == res, kActiveResolutionColor)) {
            session.ChangeResolution(res);
        }
    }

    ImGui::Checkbox("マップ配置時の向きに対応", &session.HasOrientation());

    BlockLightSpec& light = session.LightSpec();
    const size_t emissiveCellCount = editor.GetLastRenderStats().totalLights;
    ImGui::Checkbox("ブロック全体を光源にする", &light.enabled);
    if (emissiveCellCount > 0 && !light.enabled) {
        ImGui::TextColored(ImVec4(1.0f, 0.88f, 0.45f, 1.0f),
            "個別発光セル: %zu 個（セル単位で発光・照射）", emissiveCellCount);
    }
    if (light.enabled || emissiveCellCount > 0) {
        ImGui::Indent(12.0f);
        if (light.enabled) {
            float lightRgb[3] = { light.color.r / 255.0f, light.color.g / 255.0f, light.color.b / 255.0f };
            if (ImGui::ColorEdit3("発光色", lightRgb, ImGuiColorEditFlags_NoAlpha)) {
                auto toByte = [](float v) {
                    return static_cast<uint8_t>(std::clamp(static_cast<int>(v * 255.0f + 0.5f), 0, 255));
                };
                light.color = { toByte(lightRgb[0]), toByte(lightRgb[1]), toByte(lightRgb[2]) };
            }
        }
        ImGui::SliderFloat("明るさ", &light.intensity, BlockLightSpec::kMinIntensity, BlockLightSpec::kMaxIntensity, "%.2f");
        ImGui::SliderFloat("到達範囲", &light.range, BlockLightSpec::kMinRange, BlockLightSpec::kMaxRange, "%.1f ブロック");
        ImGui::Unindent(12.0f);
    }

    ImGui::TextDisabled("保存先: %s", session.BuildPreviewRelativeSavePath().c_str());

    if (ImGuiWidgets::DrawHighlightButton("1ブロックとして登録・保存", true, kSaveButtonColor)) {
        session.RequestSave();
    }
    ImGui::SameLine();
    if (ImGui::Button("新規作成")) {
        session.StartNewBlock(session.GetResolution());
    }
}

void DrawColorPaletteSection(VoxelEditor3D& editor) {
    if (!ImGui::CollapsingHeader("カラー・スポイト", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    ColorRGB& paint = editor.PaintColor();
    float rgb[3] = { paint.r / 255.0f, paint.g / 255.0f, paint.b / 255.0f };
    if (ImGui::ColorEdit3("描画色", rgb, ImGuiColorEditFlags_NoAlpha)) {
        auto toByte = [](float v) { return static_cast<uint8_t>(std::clamp(static_cast<int>(v * 255.0f + 0.5f), 0, 255)); };
        paint = { toByte(rgb[0]), toByte(rgb[1]), toByte(rgb[2]) };
    }
    ImGui::Checkbox("発光セル（1ブロック単位の光源）として配置", &editor.PaintEmissive());

    static constexpr std::array<ColorRGB, 16> kPresetColors = {{
        { 240, 240, 240 }, { 175, 180, 190 }, { 110, 115, 125 }, {  48,  50,  58 },
        { 195, 145,  90 }, { 150, 100,  58 }, {  95,  62,  36 }, { 225, 195, 125 },
        {  95, 175,  85 }, {  52, 125,  62 }, {  75, 155, 225 }, {  55,  90, 185 },
        { 225,  82,  75 }, { 235, 155,  65 }, { 240, 220,  85 }, { 175,  95, 215 }
    }};
    for (size_t i = 0; i < kPresetColors.size(); ++i) {
        if (i % 8 != 0) ImGui::SameLine();
        const auto& c = kPresetColors[i];
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::ColorButton("##preset", ImGuiWidgets::ToImVec4(c), ImGuiColorEditFlags_NoTooltip, ImVec2(24.0f, 24.0f))) {
            editor.PaintSelectedBlocks(c);
        }
        ImGui::PopID();
    }

    if (editor.GetSelection().HasSelectedBlocks() || editor.GetSelection().HasBox()) {
        if (ImGui::Button("選択範囲を描画色で塗る")) {
            editor.PaintSelectedBlocks(paint);
        }
        if (ImGui::Button("選択を発光にする")) {
            editor.SetSelectedBlocksEmissive(true);
        }
        ImGui::SameLine();
        if (ImGui::Button("選択を通常に戻す")) {
            editor.SetSelectedBlocksEmissive(false);
        }
        ImGui::TextDisabled("パレットクリックで選択範囲の色を一括変更");
    }

    if (ImGui::Button("スポイト: 選択/ホバー色を取得 (I / Alt+クリック)")) {
        editor.PickColorFromHoveredOrSelected();
    }
}

void DrawSavedUserBlocksSection(BlockEditorSession& session, const BlockRegistry& registry, BlockEditorRegistryCache& cache) {
    if (!ImGui::CollapsingHeader("登録済み自作ブロック（再編集）")) {
        return;
    }
    if (cache.userVoxelIndices.empty()) {
        ImGui::TextDisabled("まだ登録された自作ブロックはありません");
        return;
    }

    const std::string& editingId = session.GetEditingSourceBlockId();
    ImGuiWidgets::DrawCategorizedBlockGroups(
        registry,
        cache.userVoxelIndices,
        cache.userVoxelGroups,
        [&](size_t idx, const BlockDefinition& def, std::string& pendingActionId) {
            ImGuiWidgets::DrawBlockDefinitionRow(
                static_cast<int>(idx), def, def.id == editingId,
                [&]() { pendingActionId = def.id; });
        },
        [&](const std::string& blockId) { session.OpenUserBlock(blockId); });
}

void DrawBlockGridSection(const BlockEditorSession& session, VoxelEditor3D& editor) {
    if (!ImGui::CollapsingHeader("グリッド・表示・クリア", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    int layerY = editor.GetActiveLayerY();
    if (ImGui::SliderInt("編集レイヤー Y", &layerY, 0, session.GetResolution() - 1)) {
        editor.SetActiveLayerY(layerY);
    }
    EditorPanelSections::DrawCommonDisplayToggles(editor, false);
    EditorPanelSections::DrawLightingControls(editor);
    if (ImGui::Button("全消去")) {
        editor.ClearMap();
    }
}

void DrawOverwriteConfirmModal(BlockEditorSession& session) {
    if (session.HasPendingOverwriteConfirm()) {
        ImGui::OpenPopup("同名ブロックの上書き確認");
    }
    if (ImGui::BeginPopupModal("同名ブロックの上書き確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("同名のブロックファイルが既に存在します。上書きしますか？");
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.45f, 1.0f), "%s", session.GetPendingOverwriteTarget().c_str());
        ImGui::Separator();
        if (ImGuiWidgets::DrawHighlightButton("上書きして登録", true, kOverwriteButtonColor, ImVec2(140.0f, 0.0f))) {
            session.ConfirmOverwriteSave();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("キャンセル", ImVec2(120.0f, 0.0f))) {
            session.CancelOverwriteSave();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

} // namespace

void RenderBlockToolsWindow(
    BlockEditorSession& session,
    VoxelEditor3D& editor,
    const BlockRegistry& registry,
    int screenWidth,
    int screenHeight,
    float topOffsetY) {

    static BlockEditorRegistryCache s_cache;
    SyncRegistryCache(registry, s_cache);
    editor.GetMapRenderOptions().forceAllEmissive = session.GetLightSpec().enabled;

    ImGuiWidgets::DrawRightToolsPanel("ブロック編集ツール", screenWidth, screenHeight, topOffsetY, [&]() {
        EditorPanelSections::DrawCameraAndStatusHeader(editor);      ImGui::Separator();
        DrawBlockRegistrationSection(session, editor, s_cache);      ImGui::Separator();
        DrawColorPaletteSection(editor);                             ImGui::Separator();
        EditorPanelSections::DrawToolAndHistorySection(editor);      ImGui::Separator();
        EditorPanelSections::DrawSelectionAndClipboardSection(editor); ImGui::Separator();
        EditorPanelSections::DrawBulkFillSection(editor);            ImGui::Separator();
        DrawSavedUserBlocksSection(session, registry, s_cache);      ImGui::Separator();
        DrawBlockGridSection(session, editor);
    });

    DrawOverwriteConfirmModal(session);
}

} // namespace BlockEditorUI
} // namespace Core3D
