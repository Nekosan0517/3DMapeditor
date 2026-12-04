#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/BlockEditorUI.h"

#include "core3d/ImGuiManager.h"
#include "core3d/VoxelEditorUICommon.h"
#include <algorithm>
#include <array>
#include <imgui.h>
#include <string>
#include <vector>

namespace Core3D {
namespace BlockEditorUI {

namespace {

void DrawBlockRegistrationSection(EditorWorkspace& workspace) {
    if (!ImGui::CollapsingHeader("ブロック登録・保存", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    if (workspace.IsEditingExistingBlock()) {
        ImGui::TextColored(ImVec4(0.55f, 0.90f, 0.65f, 1.0f), "編集中: 既存ブロックを更新");
    }
    else {
        ImGui::TextColored(ImVec4(0.65f, 0.85f, 1.0f, 1.0f), "新規ブロックを作成中");
    }

    VoxelEditorUICommon::InputUtf8String("ブロック名", workspace.BlockName(), "例: 木のイス");
    VoxelEditorUICommon::InputUtf8String("フォルダ名", workspace.BlockCategory(), "空欄=直下 / 例: 家具");

    const auto existingCategories = workspace.GetUserBlockManager().GetExistingCategories(workspace.GetRegistry());
    if (!existingCategories.empty()) {
        const char* preview = workspace.BlockCategory().empty() ? "(直下)" : workspace.BlockCategory().c_str();
        if (ImGui::BeginCombo("既存フォルダから選択", preview)) {
            if (ImGui::Selectable("(直下)", workspace.BlockCategory().empty())) {
                workspace.BlockCategory().clear();
            }
            for (const auto& cat : existingCategories) {
                if (ImGui::Selectable(cat.c_str(), workspace.BlockCategory() == cat)) {
                    workspace.BlockCategory() = cat;
                }
            }
            ImGui::EndCombo();
        }
    }

    ImGui::Text("解像度:");
    constexpr std::array<int, 3> kResolutions = { 8, 16, 32 };
    const int currentRes = workspace.GetBlockResolution();
    for (size_t i = 0; i < kResolutions.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        const int res = kResolutions[i];
        const bool active = (currentRes == res);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        }
        const std::string resLabel = std::to_string(res) + "x" + std::to_string(res) + "x" + std::to_string(res);
        if (ImGui::Button(resLabel.c_str())) {
            workspace.ChangeBlockResolution(res);
        }
        if (active) {
            ImGui::PopStyleColor();
        }
    }

    ImGui::Checkbox("マップ配置時の向きに対応", &workspace.BlockHasOrientation());
    ImGui::TextDisabled("保存先: %s", workspace.BuildPreviewRelativeSavePath().c_str());

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.56f, 0.34f, 1.0f));
    if (ImGui::Button("1ブロックとして登録・保存")) {
        workspace.RequestSaveCurrentBlock();
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button("新規作成")) {
        workspace.StartNewBlock(workspace.GetBlockResolution());
    }
}

void DrawColorPaletteSection(VoxelEditor3D& editor) {
    if (!ImGui::CollapsingHeader("カラー・スポイト", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    ColorRGB& paint = editor.PaintColor();
    float rgb[3] = { paint.r / 255.0f, paint.g / 255.0f, paint.b / 255.0f };
    if (ImGui::ColorEdit3("描画色", rgb, ImGuiColorEditFlags_NoAlpha)) {
        paint.r = static_cast<uint8_t>(std::clamp(static_cast<int>(rgb[0] * 255.0f + 0.5f), 0, 255));
        paint.g = static_cast<uint8_t>(std::clamp(static_cast<int>(rgb[1] * 255.0f + 0.5f), 0, 255));
        paint.b = static_cast<uint8_t>(std::clamp(static_cast<int>(rgb[2] * 255.0f + 0.5f), 0, 255));
    }

    static constexpr std::array<ColorRGB, 16> kPresetColors = {{
        { 240, 240, 240 }, { 175, 180, 190 }, { 110, 115, 125 }, {  48,  50,  58 },
        { 195, 145,  90 }, { 150, 100,  58 }, {  95,  62,  36 }, { 225, 195, 125 },
        {  95, 175,  85 }, {  52, 125,  62 }, {  75, 155, 225 }, {  55,  90, 185 },
        { 225,  82,  75 }, { 235, 155,  65 }, { 240, 220,  85 }, { 175,  95, 215 }
    }};

    for (size_t i = 0; i < kPresetColors.size(); ++i) {
        if (i % 8 != 0) {
            ImGui::SameLine();
        }
        const auto& c = kPresetColors[i];
        ImGui::PushID(static_cast<int>(i));
        const ImVec4 col(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, 1.0f);
        if (ImGui::ColorButton("##preset", col, ImGuiColorEditFlags_NoTooltip, ImVec2(24.0f, 24.0f))) {
            paint = c;
        }
        ImGui::PopID();
    }

    if (ImGui::Button("スポイト: 選択/ホバー色を取得 (I / Alt+クリック)")) {
        editor.PickColorFromHoveredOrSelected();
    }
}

void DrawSavedUserBlocksSection(EditorWorkspace& workspace) {
    if (!ImGui::CollapsingHeader("登録済み自作ブロック（再編集）")) {
        return;
    }

    const auto& defs = workspace.GetRegistry().GetAll();
    std::vector<size_t> userVoxelIndices;
    for (size_t i = 0; i < defs.size(); ++i) {
        if (defs[i].sourceKind == BlockSourceKind::UserVoxel) {
            userVoxelIndices.push_back(i);
        }
    }

    if (userVoxelIndices.empty()) {
        ImGui::TextDisabled("まだ登録された自作ブロックはありません");
        return;
    }

    const std::string& editingId = workspace.GetEditingSourceBlockId();
    VoxelEditorUICommon::DrawCategorizedBlockGroups(
        defs,
        userVoxelIndices,
        [&](size_t idx, const BlockDefinition& def) {
            VoxelEditorUICommon::DrawBlockDefinitionRow(
                static_cast<int>(idx),
                def,
                def.id == editingId,
                [&]() { workspace.OpenUserBlockInEditor(def.id); });
        });
}

void DrawBlockGridSection(EditorWorkspace& workspace) {
    if (!ImGui::CollapsingHeader("グリッド・表示・クリア", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    auto& editor = workspace.GetBlockEditor();
    auto& opts = editor.GetRenderOptions();
    int layerY = editor.GetActiveLayerY();
    if (ImGui::SliderInt("編集レイヤー Y", &layerY, 0, workspace.GetBlockResolution() - 1)) {
        editor.SetActiveLayerY(layerY);
    }
    ImGui::Checkbox("グリッド", &opts.showGrid);
    ImGui::SameLine();
    ImGui::Checkbox("枠線表示", &opts.showWireframe);
    if (ImGui::Button("全消去")) {
        editor.ClearMap();
    }
}

void DrawOverwriteConfirmModal(EditorWorkspace& workspace) {
    if (workspace.HasPendingOverwriteConfirm()) {
        ImGui::OpenPopup("同名ブロックの上書き確認");
    }

    if (ImGui::BeginPopupModal("同名ブロックの上書き確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("同名のブロックファイルが既に存在します。上書きしますか？");
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.45f, 1.0f), "%s", workspace.GetPendingOverwriteTarget().c_str());
        ImGui::Separator();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.28f, 0.22f, 1.0f));
        if (ImGui::Button("上書きして登録", ImVec2(140.0f, 0.0f))) {
            workspace.ConfirmOverwriteSave();
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (ImGui::Button("キャンセル", ImVec2(120.0f, 0.0f))) {
            workspace.CancelOverwriteSave();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

} // namespace

void RenderWorkspaceTabBar(EditorWorkspace& workspace, int screenWidth, float barHeight) {
    if (!ImGuiManager::IsInitialized()) {
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(screenWidth), barHeight), ImGuiCond_Always);
    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    if (ImGui::Begin("##WorkspaceTabBar", nullptr, flags)) {
        auto drawTab = [&](const char* label, WorkspaceTab tab) {
            const bool active = (workspace.GetActiveTab() == tab);
            if (active) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.50f, 0.86f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.26f, 0.56f, 0.92f, 1.0f));
            }
            if (ImGui::Button(label, ImVec2(150.0f, 24.0f))) {
                workspace.SwitchTab(tab);
            }
            if (active) {
                ImGui::PopStyleColor(2);
            }
        };

        drawTab("マップ編集", WorkspaceTab::MapEditor);
        ImGui::SameLine();
        drawTab("ブロック編集", WorkspaceTab::BlockEditor);

        ImGui::SameLine(0.0f, 24.0f);
        const auto& ubm = workspace.GetUserBlockManager();
        ImGui::TextDisabled("user_blocks: 自作 %zu / 外部3D %zu",
            ubm.GetVoxelBlockCount(), ubm.GetModelBlockCount());

        ImGui::SameLine(0.0f, 12.0f);
        if (ImGui::SmallButton("再スキャン")) {
            workspace.ForceRescanUserBlocks();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("フォルダを開く")) {
            workspace.OpenUserBlocksFolder();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void RenderBlockToolsWindow(
    EditorWorkspace& workspace,
    int screenWidth,
    int screenHeight,
    float topOffsetY) {

    auto& editor = workspace.GetBlockEditor();
    const float panelHeight = static_cast<float>(screenHeight) - topOffsetY - 10.0f;

    VoxelEditorUICommon::DrawEditorPanel(
        "ブロック編集ツール",
        ImVec2(static_cast<float>(screenWidth - 390), topOffsetY),
        ImVec2(380.0f, panelHeight > 400.0f ? panelHeight : 640.0f),
        ImGuiWindowFlags_None,
        [&]() {
            VoxelEditorUICommon::DrawCameraAndStatusHeader(editor);
            ImGui::Separator();

            DrawBlockRegistrationSection(workspace);
            ImGui::Separator();

            DrawColorPaletteSection(editor);
            ImGui::Separator();

            VoxelEditorUICommon::DrawToolAndHistorySection(editor);
            ImGui::Separator();

            VoxelEditorUICommon::DrawSelectionAndClipboardSection(editor);
            ImGui::Separator();

            VoxelEditorUICommon::DrawBulkFillSection(editor);
            ImGui::Separator();

            DrawSavedUserBlocksSection(workspace);
            ImGui::Separator();

            DrawBlockGridSection(workspace);
        });

    DrawOverwriteConfirmModal(workspace);
}

} // namespace BlockEditorUI
} // namespace Core3D
