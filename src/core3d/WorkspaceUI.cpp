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
#include <imgui.h>

namespace Core3D {
namespace WorkspaceUI {

namespace {

constexpr float kWorkspaceTopBarHeight = 38.0f;
constexpr float kWorkspaceContentTopY = kWorkspaceTopBarHeight + 8.0f;
constexpr ImVec4 kActiveTabColor(0.20f, 0.50f, 0.86f, 1.0f);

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

void RenderWorkspaceTabBar(EditorWorkspace& workspace, int screenWidth, float barHeight) {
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
            if (ImGuiWidgets::DrawHighlightButton(
                    label,
                    workspace.GetActiveTab() == tab,
                    kActiveTabColor,
                    ImVec2(150.0f, 24.0f))) {
                workspace.SwitchTab(tab);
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

} // namespace

void Render(
    EditorWorkspace& workspace,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog) {

    if (!ImGuiManager::IsInitialized()) {
        return;
    }

    RenderWorkspaceTabBar(workspace, screenWidth, kWorkspaceTopBarHeight);

    if (workspace.IsModelImportActive()) {
        ModelImportUICallbacks importCallbacks;
        importCallbacks.onConfirm = [&workspace]() { workspace.CommitModelImport(); };
        importCallbacks.onCancel = [&workspace]() { workspace.CancelModelImport(); };
        ModelImportUI::Render(
            workspace.GetModelImportSession(),
            screenWidth,
            screenHeight,
            importCallbacks,
            kWorkspaceContentTopY);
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
            kWorkspaceContentTopY,
            kMapEditorHudConfig);
        VoxelEditorUI::RenderToolsWindow(
            workspace.GetMapEditor(),
            screenWidth,
            screenHeight,
            openFileDialog,
            callbacks,
            kWorkspaceContentTopY);
    }
    else {
        EditorHudOverlay::RenderHudOverlay(
            workspace.GetBlockEditor(),
            kWorkspaceContentTopY,
            kBlockEditorHudConfig);
        BlockEditorUI::RenderBlockToolsWindow(
            workspace.GetBlockSession(),
            workspace.GetBlockEditor(),
            workspace.GetRegistry(),
            screenWidth,
            screenHeight,
            kWorkspaceContentTopY);
    }
}

} // namespace WorkspaceUI
} // namespace Core3D
