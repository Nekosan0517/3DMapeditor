#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorPanelSections.h"

#include "core3d/ImGuiWidgets.h"
#include "core3d/VoxelEditor3D.h"
#include <imgui.h>

namespace Core3D {
namespace EditorPanelSections {

namespace {

constexpr ImVec4 kActiveToolColor(0.22f, 0.52f, 0.85f, 1.0f);

} // namespace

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
        if (ImGuiWidgets::DrawHighlightButton(label, current == mode, kActiveToolColor)) {
            editor.SetToolMode(mode);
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

void DrawCommonDisplayToggles(VoxelEditor3D& editor, bool showOrientationOption) {
    auto& mapOpts = editor.GetMapRenderOptions();
    auto& gridOpts = editor.GetGridOptions();
    ImGui::Checkbox("グリッド", &gridOpts.showGrid);
    ImGui::SameLine();
    ImGui::Checkbox("枠線表示", &mapOpts.showWireframe);
    if (showOrientationOption) {
        ImGui::Checkbox("向き矢印を表示", &mapOpts.showOrientationIndicators);
    }
}

void DrawLightingControls(VoxelEditor3D& editor) {
    auto& mapOpts = editor.GetMapRenderOptions();
    const bool emissiveOnly = (mapOpts.lightingMode == LightingDisplayMode::EmissiveOnly);
    const ImVec4 activeColor(0.26f, 0.56f, 0.38f, 1.0f);

    ImGui::TextUnformatted("光源表示モード");
    if (ImGuiWidgets::DrawHighlightButton("ブロックのみ明るく (軽量)", emissiveOnly, activeColor)) {
        mapOpts.lightingMode = LightingDisplayMode::EmissiveOnly;
    }
    ImGui::SameLine();
    if (ImGuiWidgets::DrawHighlightButton("光源を表示 (周囲照射)", !emissiveOnly, activeColor)) {
        mapOpts.lightingMode = LightingDisplayMode::FullLighting;
    }

    ImGui::SliderFloat("環境光の明るさ", &mapOpts.ambientBrightness, 0.05f, 1.0f, "%.2f");
    if (ImGui::SmallButton("昼")) { mapOpts.ambientBrightness = 1.0f; }
    ImGui::SameLine();
    if (ImGui::SmallButton("夕")) { mapOpts.ambientBrightness = 0.45f; }
    ImGui::SameLine();
    if (ImGui::SmallButton("夜")) { mapOpts.ambientBrightness = 0.12f; }

    const auto& stats = editor.GetLastRenderStats();
    if (stats.totalLights > 0) {
        ImGui::SameLine();
        if (emissiveOnly) {
            ImGui::TextDisabled("光源: %zu (発光のみ)", stats.totalLights);
        }
        else {
            ImGui::TextDisabled("光源: %zu (照射中)", stats.activeLights);
        }
    }
}

} // namespace EditorPanelSections
} // namespace Core3D
