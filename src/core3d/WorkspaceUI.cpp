#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/WorkspaceUI.h"

#include "core3d/BlockEditorUI.h"
#include "core3d/EditorHudOverlay.h"
#include "core3d/EditorWorkspace.h"
#include "core3d/ImGuiManager.h"
#include "core3d/ImGuiWidgets.h"
#include "core3d/ModelImportUI.h"
#include "core3d/VoxelEditorUI.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>

namespace Core3D {
namespace WorkspaceUI {

namespace {

constexpr ImVec4 kActiveTabColor(0.20f, 0.50f, 0.86f, 1.0f);
constexpr ImVec4 kActivePresetColor(0.22f, 0.56f, 0.42f, 1.0f);

constexpr EditorHudOverlay::HudOverlayConfig kMapEditorHudConfig{
    "操作ヘルプ（マップ編集）",
    "編集: 選択(左クリック/Shift複数) | Shift+クリック/Del 削除 | R 3軸回転ギズモ(選択/配置前)",
    "操作: Ctrl+C コピー | Ctrl+X 切取 | Ctrl+V 貼付 | Ctrl+Z/Y Undo/Redo | ギズモ: 赤X/緑Y/青Zをドラッグ"
};

constexpr EditorHudOverlay::HudOverlayConfig kBlockEditorHudConfig{
    "操作ヘルプ（ブロック編集）",
    "編集: 選択(左クリック/Shift複数) | Shift+クリック/Del 削除 | Alt+クリック/I スポイト",
    "操作: R 回転ギズモ(選択塊) | Ctrl+C/X/V コピペ | Ctrl+Z/Y Undo/Redo | 黄色矢印=正面(+Z)"
};

void DrawUiScalePopupContent() {
    UiScaleSettings settings = ImGuiManager::GetUiSettings();
    const float sliderWidth = ImGuiWidgets::Scaled(200.0f);

    ImGui::TextUnformatted("UI 表示設定");
    ImGui::Separator();

    int scalePct = static_cast<int>(std::round(settings.uiScale * 100.0f));
    ImGui::SetNextItemWidth(sliderWidth);
    if (ImGui::SliderInt("UI スケール", &scalePct, 75, 200, "%d%%")) {
        UiScaleSettings next = settings;
        next.uiScale = static_cast<float>(scalePct) / 100.0f;
        ImGuiManager::RequestUiSettings(next, false);
        settings = next.Sanitized();
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        ImGuiManager::RequestUiSettings(settings, true);
    }

    static constexpr int kScalePresets[] = { 80, 100, 125, 150, 175, 200 };
    for (int i = 0; i < 6; ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        char label[16];
        std::snprintf(label, sizeof(label), "%d%%", kScalePresets[i]);
        const bool isCurrent = (std::abs(scalePct - kScalePresets[i]) <= 2);
        if (ImGuiWidgets::DrawHighlightButton(label, isCurrent, kActivePresetColor)) {
            UiScaleSettings next = settings;
            next.uiScale = static_cast<float>(kScalePresets[i]) / 100.0f;
            ImGuiManager::RequestUiSettings(next, true);
            settings = next.Sanitized();
        }
    }

    ImGui::Spacing();
    int fontPx = static_cast<int>(std::round(settings.fontSizePx));
    ImGui::SetNextItemWidth(sliderWidth);
    if (ImGui::SliderInt("文字サイズ", &fontPx, 12, 28, "%d px")) {
        UiScaleSettings next = settings;
        next.fontSizePx = static_cast<float>(fontPx);
        ImGuiManager::RequestUiSettings(next, false);
        settings = next.Sanitized();
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        ImGuiManager::RequestUiSettings(settings, true);
    }

    struct FontPreset {
        const char* label;
        float sizePx;
    };
    static constexpr FontPreset kFontPresets[] = {
        { "小 14", 14.0f },
        { "標準 16", 16.0f },
        { "大 20", 20.0f },
        { "特大 24", 24.0f },
    };
    for (int i = 0; i < 4; ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        const bool isCurrent = (std::fabs(settings.fontSizePx - kFontPresets[i].sizePx) < 0.6f);
        if (ImGuiWidgets::DrawHighlightButton(kFontPresets[i].label, isCurrent, kActivePresetColor)) {
            UiScaleSettings next = settings;
            next.fontSizePx = kFontPresets[i].sizePx;
            ImGuiManager::RequestUiSettings(next, true);
            settings = next.Sanitized();
        }
    }

    ImGui::Separator();
    ImGui::TextDisabled("実効文字サイズ: %.1f px", settings.EffectiveFontSizePx());
    if (ImGui::Button("デフォルトに戻す (100% / 16px)")) {
        ImGuiManager::ResetUiSettings(true);
    }
    ImGui::TextDisabled("ショートカット: Ctrl + '+' / '-' / '0'");
}

void DrawTopBarScaleControls() {
    const UiScaleSettings settings = ImGuiManager::GetUiSettings();
    const int scalePct = static_cast<int>(std::round(settings.uiScale * 100.0f));
    const int fontPx = static_cast<int>(std::round(settings.fontSizePx));

    char summaryBtn[48];
    if (fontPx != static_cast<int>(UiScaleSettings::kDefaultFontSizePx)) {
        std::snprintf(summaryBtn, sizeof(summaryBtn), "表示 %d%% (%dpx)##UiScaleBtn", scalePct, fontPx);
    }
    else {
        std::snprintf(summaryBtn, sizeof(summaryBtn), "表示 %d%%##UiScaleBtn", scalePct);
    }

    const ImGuiStyle& style = ImGui::GetStyle();
    const float btnHeight = ImGui::GetFrameHeight();
    const float stepBtnW = (std::max)(btnHeight, ImGui::CalcTextSize("+").x + style.FramePadding.x * 2.0f);
    const float summaryW = ImGui::CalcTextSize(summaryBtn, nullptr, true).x + style.FramePadding.x * 2.0f;
    const float totalW = stepBtnW * 2.0f + summaryW + style.ItemSpacing.x * 2.0f;

    const float rightStartX = ImGui::GetWindowContentRegionMax().x - totalW;
    const float lastItemRightX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
    const float minNextX = lastItemRightX + style.ItemSpacing.x;
    if (rightStartX > minNextX) {
        ImGui::SameLine(rightStartX);
    }
    else {
        ImGui::SameLine();
    }

    if (ImGui::Button("-##UiScaleDown", ImVec2(stepBtnW, btnHeight))) {
        ImGuiManager::StepUiScale(-UiScaleSettings::kUiScaleStep, true);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("UI縮小 (Ctrl + -)");
    }

    ImGui::SameLine();
    if (ImGui::Button(summaryBtn, ImVec2(summaryW, btnHeight))) {
        ImGui::OpenPopup("UiScaleSettingsPopup");
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("UIスケール・文字サイズ設定");
    }

    ImGui::SameLine();
    if (ImGui::Button("+##UiScaleUp", ImVec2(stepBtnW, btnHeight))) {
        ImGuiManager::StepUiScale(UiScaleSettings::kUiScaleStep, true);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("UI拡大 (Ctrl + +)");
    }

    if (ImGui::BeginPopup("UiScaleSettingsPopup")) {
        DrawUiScalePopupContent();
        ImGui::EndPopup();
    }
}

float RenderWorkspaceTabBar(EditorWorkspace& workspace, int screenWidth) {
    const float padX = ImGuiWidgets::Scaled(12.0f);
    const float padY = ImGuiWidgets::Scaled(6.0f);
    const float btnHeight = ImGui::GetFrameHeight();
    const float barHeight = btnHeight + padY * 2.0f + 2.0f;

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

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    if (ImGui::Begin("##WorkspaceTabBar", nullptr, flags)) {
        const ImGuiStyle& style = ImGui::GetStyle();
        const float tabWidth = (std::max)(
            ImGuiWidgets::Scaled(136.0f),
            ImGui::CalcTextSize("ブロック編集").x + style.FramePadding.x * 2.0f + ImGuiWidgets::Scaled(24.0f));

        auto drawTab = [&](const char* label, WorkspaceTab tab) {
            if (ImGuiWidgets::DrawHighlightButton(
                    label,
                    workspace.GetActiveTab() == tab,
                    kActiveTabColor,
                    ImVec2(tabWidth, btnHeight))) {
                workspace.SwitchTab(tab);
            }
        };

        drawTab("マップ編集", WorkspaceTab::MapEditor);
        ImGui::SameLine();
        drawTab("ブロック編集", WorkspaceTab::BlockEditor);

        ImGui::SameLine(0.0f, ImGuiWidgets::Scaled(18.0f));
        ImGui::AlignTextToFramePadding();
        const auto& ubm = workspace.GetUserBlockManager();
        if (ImGui::GetContentRegionAvail().x > ImGuiWidgets::Scaled(420.0f)) {
            ImGui::TextDisabled("user_blocks: 自作 %zu / 外部3D %zu",
                ubm.GetVoxelBlockCount(), ubm.GetModelBlockCount());
            ImGui::SameLine(0.0f, ImGuiWidgets::Scaled(10.0f));
        }
        if (ImGui::Button("再スキャン", ImVec2(0.0f, btnHeight))) {
            workspace.ForceRescanUserBlocks();
        }
        ImGui::SameLine();
        if (ImGui::Button("フォルダを開く", ImVec2(0.0f, btnHeight))) {
            workspace.OpenUserBlocksFolder();
        }

        DrawTopBarScaleControls();
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    return barHeight;
}

} // namespace

void Render(
    EditorWorkspace& workspace,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog) {

    if (!ImGuiManager::IsInitialized()) {
        return;
    }

    const float barHeight = RenderWorkspaceTabBar(workspace, screenWidth);
    const float contentTopY = barHeight + ImGuiWidgets::Scaled(8.0f);

    if (workspace.IsModelImportActive()) {
        ModelImportUICallbacks importCallbacks;
        importCallbacks.onConfirm = [&workspace]() { workspace.CommitModelImport(); };
        importCallbacks.onCancel = [&workspace]() { workspace.CancelModelImport(); };
        ModelImportUI::Render(
            workspace.GetModelImportSession(),
            screenWidth,
            screenHeight,
            importCallbacks,
            contentTopY);
        return;
    }

    if (workspace.GetActiveTab() == WorkspaceTab::MapEditor) {
        MapEditorUICallbacks callbacks;
        callbacks.onEditUserVoxelBlock = [&workspace](const std::string& blockId) {
            workspace.OpenUserBlockInEditor(blockId);
        };
        callbacks.onCreateNewUserBlock = [&workspace]() {
            workspace.GetBlockSession().StartNewBlock(workspace.GetBlockSession().GetResolution());
            workspace.SwitchTab(WorkspaceTab::BlockEditor);
        };
        callbacks.onImportModelFile = [&workspace](const std::string& filePath) {
            workspace.BeginModelImport(filePath);
        };
        callbacks.onAdjustModelBlock = [&workspace](const std::string& blockId) {
            workspace.BeginModelAdjust(blockId);
        };
        callbacks.userVoxelCount = workspace.GetUserBlockManager().GetVoxelBlockCount();
        callbacks.userModelCount = workspace.GetUserBlockManager().GetModelBlockCount();

        EditorHudOverlay::RenderHudOverlay(
            workspace.GetMapEditor(),
            contentTopY,
            kMapEditorHudConfig);
        VoxelEditorUI::RenderToolsWindow(
            workspace.GetMapEditor(),
            screenWidth,
            screenHeight,
            openFileDialog,
            callbacks,
            contentTopY);
    }
    else {
        EditorHudOverlay::RenderHudOverlay(
            workspace.GetBlockEditor(),
            contentTopY,
            kBlockEditorHudConfig);
        BlockEditorUI::RenderBlockToolsWindow(
            workspace.GetBlockSession(),
            workspace.GetBlockEditor(),
            workspace.GetRegistry(),
            screenWidth,
            screenHeight,
            contentTopY);
    }
}

} // namespace WorkspaceUI
} // namespace Core3D
