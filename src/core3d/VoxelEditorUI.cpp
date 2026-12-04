#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditorUI.h"

#include "core3d/ImGuiManager.h"
#include <imgui.h>

namespace Core3D {
namespace VoxelEditorUI {

namespace {

template <typename BodyFn>
void DrawEditorPanel(
    const char* title,
    const ImVec2& defaultPos,
    const ImVec2& defaultSize,
    ImGuiWindowFlags flags,
    BodyFn&& drawBody) {
    if (!ImGuiManager::IsInitialized()) {
        return;
    }

    ImGui::SetNextWindowPos(defaultPos, ImGuiCond_FirstUseEver);
    if (defaultSize.x > 0.0f && defaultSize.y > 0.0f) {
        ImGui::SetNextWindowSize(defaultSize, ImGuiCond_FirstUseEver);
    }

    if (ImGui::Begin(title, nullptr, flags)) {
        drawBody();
    }
    ImGui::End();
}

void DrawToolAndHistorySection(VoxelEditor3D& editor) {
    ImGui::Text("ツール (1〜4キー)");

    const VoxelToolMode current = editor.GetToolMode();
    auto drawModeButton = [&](const char* label, VoxelToolMode mode) {
        bool active = (current == mode);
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
    drawModeButton("3:一括配置", VoxelToolMode::Fill);
    ImGui::SameLine();
    drawModeButton("4:移動", VoxelToolMode::Move);
    ImGui::SameLine();
    ImGui::BeginDisabled(editor.GetClipboard().IsEmpty());
    drawModeButton("貼付", VoxelToolMode::Paste);
    ImGui::EndDisabled();

    // Undo / Redo controls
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
        ImGui::TextDisabled("未選択 (Ctrl+クリック / 選択ツール)");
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
        auto dims = clip.GetDimensions();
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
        editor.SetFillCornerA({ cornerA[0], cornerA[1], cornerA[2] });
    }
    if (ImGui::InputInt3("終点 B (X,Y,Z)", cornerB)) {
        editor.SetFillCornerB({ cornerB[0], cornerB[1], cornerB[2] });
    }

    if (auto bounds = editor.GetActiveFillBounds()) {
        auto sz = bounds->GetSize();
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

void DrawPaletteSection(VoxelEditor3D& editor, const FileDialogFn& openFileDialog) {
    if (!ImGui::CollapsingHeader("ブロック・向き", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    const auto& defs = editor.GetRegistry().GetAll();
    const size_t selectedIdx = editor.GetSelectedBlockIndex();
    for (size_t i = 0; i < defs.size(); ++i) {
        const auto& def = defs[i];
        bool selected = (i == selectedIdx);

        ImGui::PushID(static_cast<int>(i));
        ImVec4 swatch(def.color.r / 255.0f, def.color.g / 255.0f, def.color.b / 255.0f, 1.0f);
        ImGui::ColorButton("##swatch", swatch, ImGuiColorEditFlags_NoTooltip, ImVec2(14, 14));
        ImGui::SameLine();
        if (ImGui::Selectable(def.displayName.c_str(), selected)) {
            editor.SetSelectedBlockIndex(i);
        }
        ImGui::PopID();
    }

    if (ImGui::Button("3Dモデルをブロック登録...") && openFileDialog) {
        std::string path = openFileDialog(
            false,
            "3Dモデル (*.fbx;*.gltf;*.glb;*.obj;*.dae)\0*.fbx;*.gltf;*.glb;*.obj;*.dae\0すべてのファイル (*.*)\0*.*\0",
            "",
            "glb");
        if (!path.empty()) {
            editor.RegisterModelBlock(path);
        }
    }

    ImGui::Separator();

    const char* facingNames[] = { "北 (+Z)", "東 (+X)", "南 (-Z)", "西 (-X)", "上 (+Y)", "下 (-Y)" };
    int facingIdx = static_cast<int>(editor.PlacementFacing());
    if (ImGui::Combo("向き", &facingIdx, facingNames, 6)) {
        editor.PlacementFacing() = static_cast<BlockFacing>(facingIdx);
    }
    ImGui::Text("回転角: %d°", QuarterTurnToDegrees(editor.PlacementTurn()));
    if (ImGui::Button("左回転 (-90°)")) {
        RotateBlockCounterClockwise(editor.PlacementFacing(), editor.PlacementTurn());
    }
    ImGui::SameLine();
    if (ImGui::Button("右回転 (+90°)")) {
        RotateBlockClockwise(editor.PlacementFacing(), editor.PlacementTurn());
    }
    ImGui::Checkbox("選択/移動時 WASD で指したブロックを回転", &editor.RotateHoveredOnR());
}

void DrawGridAndIoSection(
    VoxelEditor3D& editor,
    const FileDialogFn& openFileDialog) {

    if (ImGui::CollapsingHeader("グリッド・表示・保存", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& opts = editor.GetRenderOptions();
        ImGui::InputInt("編集レイヤー Y", &editor.ActiveLayerY());
        ImGui::Checkbox("グリッド", &opts.showGrid);
        ImGui::SameLine();
        ImGui::Checkbox("枠線表示", &opts.showWireframe);
        ImGui::Checkbox("向き矢印を表示", &opts.showOrientationIndicators);

        ImGui::Separator();

        if (ImGui::Button("JSON保存") && openFileDialog) {
            std::string path = openFileDialog(true, "JSONファイル (*.json)\0*.json\0すべてのファイル (*.*)\0*.*\0", "voxel_map.json", "json");
            if (!path.empty()) {
                editor.SaveToJson(path);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("JSON読込") && openFileDialog) {
            std::string path = openFileDialog(false, "JSONファイル (*.json)\0*.json\0すべてのファイル (*.*)\0*.*\0", "voxel_map.json", "json");
            if (!path.empty()) {
                editor.LoadFromJson(path);
            }
        }

        if (ImGui::Button("デモ配置")) {
            editor.PopulateDemoBlocks(true);
        }
        ImGui::SameLine();
        if (ImGui::Button("全消去")) {
            editor.ClearMap();
        }
    }
}

} // namespace

void RenderHudOverlay(const VoxelEditor3D& editor) {
    DrawEditorPanel(
        "操作ヘルプ",
        ImVec2(10.0f, 10.0f),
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
            ImGui::Text("ツール: [1]配置 | [2]範囲選択 | [3]一括配置(Enter) | [4]移動(ドラッグ)");
            ImGui::Text("編集: Ctrl+クリック 選択 | Ctrl+Shift+クリック 複数選択 | Shift+クリック/Del 削除");
            ImGui::Text("操作: Ctrl+C コピー | Ctrl+X 切取 | Ctrl+V 貼付 | Ctrl+Z/Y Undo/Redo | WASD 向き");
            ImGui::Separator();
            ImGui::TextDisabled("レイヤーY: %d (↑/↓) | ブロック: %zu | 選択: %zu | コピー: %zu",
                editor.GetActiveLayerY(),
                editor.GetMap().GetBlockCount(),
                editor.GetSelection().GetSelectedBlockCount(),
                editor.GetClipboard().GetBlockCount());
        });
}

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int /*screenHeight*/,
    const FileDialogFn& openFileDialog) {

    DrawEditorPanel(
        "3Dマップ編集ツール",
        ImVec2(static_cast<float>(screenWidth - 380), 10.0f),
        ImVec2(370.0f, 680.0f),
        ImGuiWindowFlags_None,
        [&]() {
            if (ImGui::Button("視点リセット (C)")) {
                editor.ResetCameraAndSelection();
            }
            ImGui::SameLine();
            ImGui::Checkbox("配置時に自動追従", &editor.AutoFollowPlacedBlock());
            ImGui::TextWrapped("状態: %s", editor.GetStatusMessage().c_str());
            ImGui::Separator();

            DrawToolAndHistorySection(editor);
            ImGui::Separator();

            DrawSelectionAndClipboardSection(editor);
            ImGui::Separator();

            DrawBulkFillSection(editor);
            ImGui::Separator();

            DrawPaletteSection(editor, openFileDialog);
            ImGui::Separator();

            DrawGridAndIoSection(editor, openFileDialog);
        });
}

} // namespace VoxelEditorUI
} // namespace Core3D
