#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditorUI.h"

#include "core3d/VoxelEditorUICommon.h"
#include <imgui.h>
#include <string>
#include <vector>

namespace Core3D {
namespace VoxelEditorUI {

namespace {

void DrawPaletteRow(
    VoxelEditor3D& editor,
    size_t defIndex,
    const BlockDefinition& def,
    size_t selectedIdx,
    const MapEditorUICallbacks& callbacks) {

    const bool canEdit =
        (def.sourceKind == BlockSourceKind::UserVoxel) &&
        static_cast<bool>(callbacks.onEditUserVoxelBlock);

    VoxelEditorUICommon::DrawBlockDefinitionRow(
        static_cast<int>(defIndex),
        def,
        defIndex == selectedIdx,
        [&]() { editor.SetSelectedBlockIndex(defIndex); },
        canEdit ? "編集" : nullptr,
        canEdit ? std::function<void()>([&]() { callbacks.onEditUserVoxelBlock(def.id); }) : nullptr);
}

void DrawPaletteSection(
    VoxelEditor3D& editor,
    const FileDialogFn& openFileDialog,
    const MapEditorUICallbacks& callbacks) {

    if (!ImGui::CollapsingHeader("ブロック・向き", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    const auto& defs = editor.GetRegistry().GetAll();
    const size_t selectedIdx = editor.GetSelectedBlockIndex();

    std::vector<size_t> builtinIndices;
    std::vector<size_t> userIndices;
    std::vector<size_t> externalIndices;

    for (size_t i = 0; i < defs.size(); ++i) {
        switch (defs[i].sourceKind) {
            case BlockSourceKind::Builtin:       builtinIndices.push_back(i);  break;
            case BlockSourceKind::ExternalModel: externalIndices.push_back(i); break;
            case BlockSourceKind::UserVoxel:
            case BlockSourceKind::UserModel:     userIndices.push_back(i);     break;
        }
    }

    if (ImGui::TreeNodeEx("標準ブロック", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (size_t idx : builtinIndices) {
            DrawPaletteRow(editor, idx, defs[idx], selectedIdx, callbacks);
        }
        ImGui::TreePop();
    }

    if (ImGui::TreeNodeEx("ユーザーブロック", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::TextDisabled("自作: %zu / 外部3D: %zu（自動スキャン有効）",
            callbacks.userVoxelCount, callbacks.userModelCount);
        if (callbacks.onCreateNewUserBlock && ImGui::SmallButton("新規作成")) {
            callbacks.onCreateNewUserBlock();
        }
        if (callbacks.onRescanUserBlocks) {
            ImGui::SameLine();
            if (ImGui::SmallButton("再スキャン")) {
                callbacks.onRescanUserBlocks();
            }
        }
        if (callbacks.onOpenUserBlocksFolder) {
            ImGui::SameLine();
            if (ImGui::SmallButton("フォルダを開く")) {
                callbacks.onOpenUserBlocksFolder();
            }
        }

        if (userIndices.empty()) {
            ImGui::TextDisabled("未登録（ブロック編集タブで作成 or user_blocks へ配置）");
        }
        else {
            VoxelEditorUICommon::DrawCategorizedBlockGroups(
                defs,
                userIndices,
                [&](size_t idx, const BlockDefinition& def) {
                    DrawPaletteRow(editor, idx, def, selectedIdx, callbacks);
                });
        }
        ImGui::TreePop();
    }

    if (!externalIndices.empty()) {
        if (ImGui::TreeNodeEx("外部モデル（直接参照）", ImGuiTreeNodeFlags_DefaultOpen)) {
            for (size_t idx : externalIndices) {
                DrawPaletteRow(editor, idx, defs[idx], selectedIdx, callbacks);
            }
            ImGui::TreePop();
        }
    }

    if (ImGui::Button("3Dモデルを直接登録...") && openFileDialog) {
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
    if (ImGui::Button("X +90°")) {
        RotateBlockAroundWorldAxis(editor.PlacementFacing(), editor.PlacementTurn(), RotateAxis::X, 1);
    }
    ImGui::SameLine();
    if (ImGui::Button("Y +90°")) {
        RotateBlockAroundWorldAxis(editor.PlacementFacing(), editor.PlacementTurn(), RotateAxis::Y, 1);
    }
    ImGui::SameLine();
    if (ImGui::Button("Z +90°")) {
        RotateBlockAroundWorldAxis(editor.PlacementFacing(), editor.PlacementTurn(), RotateAxis::Z, 1);
    }
    const bool gizmoOpen = editor.IsRotateGizmoVisible();
    if (gizmoOpen) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.58f, 0.42f, 1.0f));
    }
    if (ImGui::Button(gizmoOpen ? "3軸回転ギズモを閉じる (R)" : "3軸回転ギズモを表示 (R)")) {
        editor.ToggleRotateGizmo();
    }
    if (gizmoOpen) {
        ImGui::PopStyleColor();
    }
    ImGui::Checkbox("選択時(未選択) WASD で指したブロックを回転", &editor.RotateHoveredOnR());
}

void DrawGridAndIoSection(
    VoxelEditor3D& editor,
    const FileDialogFn& openFileDialog) {

    if (!ImGui::CollapsingHeader("グリッド・表示・保存", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    auto& opts = editor.GetRenderOptions();
    ImGui::InputInt("編集レイヤー Y", &editor.ActiveLayerY());
    ImGui::Checkbox("グリッド", &opts.showGrid);
    ImGui::SameLine();
    ImGui::Checkbox("枠線表示", &opts.showWireframe);
    ImGui::Checkbox("向き矢印を表示", &opts.showOrientationIndicators);

    ImGui::Separator();

    if (ImGui::Button("JSON保存") && openFileDialog) {
        std::string path = openFileDialog(
            true,
            "JSONファイル (*.json)\0*.json\0すべてのファイル (*.*)\0*.*\0",
            "voxel_map.json",
            "json");
        if (!path.empty()) {
            editor.SaveToJson(path);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("JSON読込") && openFileDialog) {
        std::string path = openFileDialog(
            false,
            "JSONファイル (*.json)\0*.json\0すべてのファイル (*.*)\0*.*\0",
            "voxel_map.json",
            "json");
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

} // namespace

void RenderHudOverlay(const VoxelEditor3D& editor, float topOffsetY) {
    VoxelEditorUICommon::RenderHudOverlay(editor, topOffsetY, false);
}

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog,
    const MapEditorUICallbacks& callbacks,
    float topOffsetY) {

    const float panelHeight = static_cast<float>(screenHeight) - topOffsetY - 10.0f;
    VoxelEditorUICommon::DrawEditorPanel(
        "3Dマップ編集ツール",
        ImVec2(static_cast<float>(screenWidth - 390), topOffsetY),
        ImVec2(380.0f, panelHeight > 400.0f ? panelHeight : 640.0f),
        ImGuiWindowFlags_None,
        [&]() {
            VoxelEditorUICommon::DrawCameraAndStatusHeader(editor);
            ImGui::Separator();

            VoxelEditorUICommon::DrawToolAndHistorySection(editor);
            ImGui::Separator();

            VoxelEditorUICommon::DrawSelectionAndClipboardSection(editor);
            ImGui::Separator();

            VoxelEditorUICommon::DrawBulkFillSection(editor);
            ImGui::Separator();

            DrawPaletteSection(editor, openFileDialog, callbacks);
            ImGui::Separator();

            DrawGridAndIoSection(editor, openFileDialog);
        });
}

} // namespace VoxelEditorUI
} // namespace Core3D
