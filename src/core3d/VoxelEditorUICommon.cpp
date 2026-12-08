#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditorUICommon.h"

#include "core3d/ImGuiManager.h"
#include <algorithm>
#include <cstring>
#include <map>

namespace Core3D {
namespace VoxelEditorUICommon {

void DrawEditorPanel(
    const char* title,
    const ImVec2& defaultPos,
    const ImVec2& defaultSize,
    ImGuiWindowFlags flags,
    const std::function<void()>& drawBody) {

    if (!ImGuiManager::IsInitialized()) {
        return;
    }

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

void DrawBlockDefinitionRow(
    int pushId,
    const BlockDefinition& def,
    bool selected,
    const std::function<void()>& onSelect,
    const char* actionLabel,
    const std::function<void()>& onAction) {

    const bool hasAction = (actionLabel != nullptr && onAction != nullptr);
    ImGui::PushID(pushId);
    const ImVec4 swatch(def.color.r / 255.0f, def.color.g / 255.0f, def.color.b / 255.0f, 1.0f);
    ImGui::ColorButton("##swatch", swatch, ImGuiColorEditFlags_NoTooltip, ImVec2(14.0f, 14.0f));
    ImGui::SameLine();

    std::string label = def.displayName;
    if (def.sourceKind == BlockSourceKind::UserModel) {
        label += " [3D]";
    }

    const float rowWidth = hasAction ? (ImGui::GetContentRegionAvail().x - 52.0f) : 0.0f;
    if (ImGui::Selectable(label.c_str(), selected, 0, ImVec2((rowWidth > 40.0f ? rowWidth : 0.0f), 0.0f))) {
        if (onSelect) {
            onSelect();
        }
    }

    if (hasAction) {
        ImGui::SameLine();
        if (ImGui::SmallButton(actionLabel)) {
            onAction();
        }
    }
    ImGui::PopID();
}

void DrawCategorizedBlockGroups(
    const std::vector<BlockDefinition>& defs,
    const std::vector<size_t>& indices,
    const std::function<void(size_t defIndex, const BlockDefinition& def)>& drawRow) {

    std::map<std::string, std::vector<size_t>> byCategory;
    for (size_t idx : indices) {
        if (idx < defs.size()) {
            byCategory[defs[idx].category].push_back(idx);
        }
    }

    for (const auto& [category, list] : byCategory) {
        if (category.empty()) {
            for (size_t idx : list) {
                drawRow(idx, defs[idx]);
            }
        }
        else {
            const std::string folderLabel = "[フォルダ] " + category;
            if (ImGui::TreeNodeEx(folderLabel.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                for (size_t idx : list) {
                    drawRow(idx, defs[idx]);
                }
                ImGui::TreePop();
            }
        }
    }
}

void DrawCameraAndStatusHeader(VoxelEditor3D& editor) {
    if (ImGui::Button("視点リセット (C)")) {
        editor.ResetCameraAndSelection();
    }
    ImGui::SameLine();
    ImGui::Checkbox("配置時に自動追従", &editor.AutoFollowPlacedBlock());
    ImGui::TextWrapped("状態: %s", editor.GetStatusMessage().c_str());
}

void DrawToolAndHistorySection(VoxelEditor3D& editor) {
    ImGui::Text("ツール (1〜6キー / R: 回転ギズモ)");

    const VoxelToolMode current = editor.GetToolMode();
    auto drawModeButton = [&](const char* label, VoxelToolMode mode) {
        const bool active = (current == mode);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        }
        if (ImGui::Button(label)) {
            editor.SetToolMode(mode);
        }
        if (active) {
            ImGui::PopStyleColor();
        }
    };

    drawModeButton("1:配置", VoxelToolMode::Place);
    ImGui::SameLine();
    drawModeButton("2:選択", VoxelToolMode::Select);
    ImGui::SameLine();
    drawModeButton("3:範囲選択", VoxelToolMode::RangeSelect);

    drawModeButton("4:一括配置", VoxelToolMode::Fill);
    ImGui::SameLine();
    drawModeButton("5:移動", VoxelToolMode::Move);
    ImGui::SameLine();
    drawModeButton("6:回転", VoxelToolMode::Rotate);

    ImGui::BeginDisabled(editor.GetClipboard().IsEmpty());
    drawModeButton("貼付", VoxelToolMode::Paste);
    ImGui::EndDisabled();

    const auto& history = editor.GetHistory();
    ImGui::BeginDisabled(!history.CanUndo());
    if (ImGui::Button("Undo (Ctrl+Z)")) {
        editor.Undo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!history.CanRedo());
    if (ImGui::Button("Redo (Ctrl+Y)")) {
        editor.Redo();
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("履歴: Undo %zu / Redo %zu", history.GetUndoCount(), history.GetRedoCount());
}

void DrawSelectionAndClipboardSection(VoxelEditor3D& editor) {
    const auto& sel = editor.GetSelection();
    const auto& clip = editor.GetClipboard();

    ImGui::Text("選択・クリップボード");
    if (sel.HasSelectedBlocks()) {
        ImGui::Text("選択中: %zu 個", sel.GetSelectedBlockCount());
        if (auto primary = sel.GetPrimaryCoord()) {
            ImGui::SameLine();
            ImGui::TextDisabled("(基準: %d,%d,%d)", primary->x, primary->y, primary->z);
        }
    }
    else {
        ImGui::TextDisabled("未選択 (選択 / 範囲選択ツール)");
    }

    ImGui::BeginDisabled(!sel.HasSelectedBlocks() && !sel.HasBox());
    if (ImGui::Button("コピー (Ctrl+C)")) {
        editor.CopySelection();
    }
    ImGui::SameLine();
    if (ImGui::Button("切取 (Ctrl+X)")) {
        editor.CutSelection();
    }
    ImGui::SameLine();
    if (ImGui::Button("削除 (Del)")) {
        editor.DeleteSelectedBlocks();
    }
    ImGui::EndDisabled();

    ImGui::BeginDisabled(clip.IsEmpty());
    if (ImGui::Button("貼付 (Ctrl+V)")) {
        editor.EnterPasteMode();
    }
    ImGui::SameLine();
    if (ImGui::Button("左回転 -90°")) {
        editor.RotateClipboard(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("右回転 +90°")) {
        editor.RotateClipboard(true);
    }
    ImGui::EndDisabled();

    if (!clip.IsEmpty()) {
        const auto dims = clip.GetDimensions();
        ImGui::TextDisabled("コピー中: %zu 個 (%dx%dx%d)",
            clip.GetBlockCount(), dims.x, dims.y, dims.z);
    }

    if (!sel.IsEmpty()) {
        if (ImGui::SmallButton("選択解除")) {
            editor.ClearSelection();
        }
        if (auto box = sel.GetBoxBounds()) {
            ImGui::SameLine();
            if (ImGui::SmallButton("選択範囲を一括配置へ")) {
                editor.SetFillCorners(box->min, box->max);
            }
        }
    }
}

void DrawBulkFillSection(VoxelEditor3D& editor) {
    if (!ImGui::CollapsingHeader("一括配置（面・壁・屋根・箱）", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    auto shapeNameGetter = [](void*, int idx) -> const char* {
        return FillShapeToDisplayName(static_cast<VoxelFillShape>(idx));
    };
    int shapeIdx = static_cast<int>(editor.GetFillShape());
    if (ImGui::Combo("形状", &shapeIdx, shapeNameGetter, nullptr, FILL_SHAPE_COUNT)) {
        editor.SetFillShape(static_cast<VoxelFillShape>(shapeIdx));
    }

    ImGui::Text("手順: %s", FillStepToDisplayName(editor.GetFillStep()));
    ImGui::Checkbox("3クリック目で自動実行", &editor.FillAutoApplyOnConfirm());

    int cornerA[3] = { editor.FillCornerA().x, editor.FillCornerA().y, editor.FillCornerA().z };
    int cornerB[3] = { editor.FillCornerB().x, editor.FillCornerB().y, editor.FillCornerB().z };
    if (ImGui::InputInt3("始点 A (X,Y,Z)", cornerA)) {
        editor.SetFillCornerA(editor.ClampCoordToEditBounds({ cornerA[0], cornerA[1], cornerA[2] }));
    }
    if (ImGui::InputInt3("終点 B (X,Y,Z)", cornerB)) {
        editor.SetFillCornerB(editor.ClampCoordToEditBounds({ cornerB[0], cornerB[1], cornerB[2] }));
    }

    if (auto bounds = editor.GetActiveFillBounds()) {
        const auto sz = bounds->GetSize();
        ImGui::Text("範囲: (%d,%d,%d)〜(%d,%d,%d) | %dx%dx%d",
            bounds->min.x, bounds->min.y, bounds->min.z,
            bounds->max.x, bounds->max.y, bounds->max.z,
            sz.x, sz.y, sz.z);
    }
    else {
        ImGui::TextDisabled("起点 → XZ範囲 → 高さY の順にクリック (Escで取消)");
    }

    ImGui::BeginDisabled(!editor.GetActiveFillBounds().has_value());
    if (ImGui::Button("一括配置 (Enter)")) {
        editor.ApplyFill();
    }
    ImGui::SameLine();
    if (ImGui::Button("範囲消去")) {
        editor.ClearFillRegion();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("リセット##Fill")) {
        editor.ResetFillCorners();
    }
}

void RenderHudOverlay(const VoxelEditor3D& editor, float topOffsetY, bool isBlockEditorMode) {
    const char* windowTitle = isBlockEditorMode ? "操作ヘルプ（ブロック編集）" : "操作ヘルプ（マップ編集）";
    DrawEditorPanel(
        windowTitle,
        ImVec2(10.0f, topOffsetY),
        ImVec2(0.0f, 0.0f),
        ImGuiWindowFlags_AlwaysAutoResize,
        [&]() {
            const ImVec4 accentColor(0.63f, 0.86f, 1.0f, 1.0f);
            ImGui::TextColored(accentColor, "ツール: %s", ToolModeToDisplayName(editor.GetToolMode()));
            if (editor.GetToolMode() == VoxelToolMode::Fill) {
                ImGui::TextColored(accentColor, "一括配置手順: %s (Esc:取消 | Enter:実行 | Ctrl+Z:Undo)",
                    FillStepToDisplayName(editor.GetFillStep()));
            }
            ImGui::Separator();
            ImGui::Text("視点: 右ドラッグ 回転 | 中ドラッグ 平行移動 | ホイール 拡大縮小 | C リセット");
            ImGui::Text("ツール: [1]配置 | [2]選択 | [3]範囲選択 | [4]一括配置 | [5]移動 | [6]回転");
            if (isBlockEditorMode) {
                ImGui::Text("編集: 選択(左クリック/Shift複数) | Shift+クリック/Del 削除 | Alt+クリック/I スポイト");
                ImGui::Text("操作: R 回転ギズモ(選択塊) | Ctrl+C/X/V コピペ | Ctrl+Z/Y Undo/Redo | 黄色矢印=正面(+Z)");
            }
            else {
                ImGui::Text("編集: 選択(左クリック/Shift複数) | Shift+クリック/Del 削除 | R 3軸回転ギズモ(選択/配置前)");
                ImGui::Text("操作: Ctrl+C コピー | Ctrl+X 切取 | Ctrl+V 貼付 | Ctrl+Z/Y Undo/Redo | ギズモ: 赤X/緑Y/青Zをドラッグ");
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
            ImGui::TextDisabled("FPS: %.1f (%.1f ms) | チャンク: %zu/%zu | 三角形: %zu | DrawCall: %zu",
                fps,
                frameMs,
                stats.visibleChunks,
                stats.totalChunks,
                stats.drawnTriangles,
                stats.drawCalls);
        });
}

} // namespace VoxelEditorUICommon
} // namespace Core3D
