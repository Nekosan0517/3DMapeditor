#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorHudOverlay.h"

#include "core3d/ImGuiWidgets.h"
#include "core3d/VoxelEditor3D.h"
#include <algorithm>
#include <imgui.h>

namespace Core3D {
namespace EditorHudOverlay {

void RenderHudOverlay(
    const VoxelEditor3D& editor,
    float topOffsetY,
    const HudOverlayConfig& config) {

    const char* windowTitle = (config.title && config.title[0] != '\0') ? config.title : "操作ヘルプ";
    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    const float maxHudWidth = (displaySize.x > 0.0f)
        ? (std::max)(ImGuiWidgets::Scaled(320.0f), displaySize.x * 0.56f)
        : ImGuiWidgets::Scaled(720.0f);
    const float maxHudHeight = (displaySize.y > 0.0f)
        ? (std::max)(ImGuiWidgets::Scaled(180.0f), displaySize.y * 0.65f)
        : ImGuiWidgets::Scaled(480.0f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(maxHudWidth, maxHudHeight));
    ImGuiWidgets::DrawEditorPanel(
        windowTitle,
        ImVec2(ImGuiWidgets::Scaled(10.0f), topOffsetY),
        ImVec2(0.0f, 0.0f),
        ImGuiWindowFlags_AlwaysAutoResize,
        [&]() {
            const float wrapPosX = (std::max)(ImGuiWidgets::Scaled(200.0f), maxHudWidth - ImGui::GetStyle().WindowPadding.x * 2.0f);
            ImGui::PushTextWrapPos(wrapPosX);
            const ImVec4 accentColor(0.63f, 0.86f, 1.0f, 1.0f);
            ImGui::TextColored(accentColor, "ツール: %s", ToolModeToDisplayName(editor.GetToolMode()));
            if (editor.GetToolMode() == VoxelToolMode::Fill) {
                ImGui::TextColored(accentColor, "一括配置手順: %s (Esc:取消 | Enter:実行 | Ctrl+Z:Undo)",
                    FillStepToDisplayName(editor.GetFillStep()));
            }
            ImGui::Separator();
            ImGui::Text("視点: 右ドラッグ 回転 | 中ドラッグ 平行移動 | ホイール 拡大縮小 | C リセット");
            ImGui::Text("ツール: [1]配置 | [2]選択 | [3]範囲選択 | [4]一括配置 | [5]移動 | [6]回転");
            if (config.primaryHelpLine && config.primaryHelpLine[0] != '\0') {
                ImGui::TextUnformatted(config.primaryHelpLine);
            }
            if (config.secondaryHelpLine && config.secondaryHelpLine[0] != '\0') {
                ImGui::TextUnformatted(config.secondaryHelpLine);
            }
            ImGui::Separator();
            ImGui::TextDisabled("レイヤーY: %d (↑/↓) | ボクセル: %zu | 選択: %zu | コピー: %zu",
                editor.GetActiveLayerY(),
                editor.GetMap().GetBlockCount(),
                editor.GetSelection().GetSelectedBlockCount(),
                editor.GetClipboard().GetBlockCount());
            const float fps = ImGui::GetIO().Framerate;
            const float frameMs = (fps > 0.001f) ? (1000.0f / fps) : 0.0f;
            const VoxelRenderStats& stats = editor.GetLastRenderStats();
            const char* lightLabel = (editor.GetMapRenderOptions().lightingMode == LightingDisplayMode::FullLighting)
                ? "周囲照射" : "発光のみ";
            ImGui::TextDisabled("FPS: %.1f (%.1f ms) | チャンク: %zu/%zu | 三角形: %zu | DrawCall: %zu | 光源: %zu (%s)",
                fps,
                frameMs,
                stats.visibleChunks,
                stats.totalChunks,
                stats.drawnTriangles,
                stats.drawCalls,
                stats.totalLights,
                lightLabel);
            ImGui::PopTextWrapPos();
        });
}

} // namespace EditorHudOverlay
} // namespace Core3D
