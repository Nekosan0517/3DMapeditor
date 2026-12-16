#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditorUI.h"

#include "core3d/EditorPanelSections.h"
#include "core3d/ImGuiWidgets.h"
#include "core3d/VoxelReplaceUI.h"
#include <cstdint>
#include <imgui.h>
#include <string>
#include <vector>

namespace Core3D {
namespace VoxelEditorUI {

namespace {

constexpr int kBlockFacingCount = 6;
constexpr ImVec4 kGizmoActiveColor(0.22f, 0.58f, 0.42f, 1.0f);

struct MapPaletteCache {
    const BlockRegistry* registry = nullptr;
    uint64_t generation = 0;
    std::vector<size_t> builtinIndices;
    std::vector<size_t> userIndices;
    std::vector<size_t> externalIndices;
    ImGuiWidgets::CategorizedBlockCache userGroups;
};

void SyncPaletteCache(const BlockRegistry& registry, MapPaletteCache& cache) {
    const uint64_t generation = registry.GetGeneration();
    if (cache.registry == &registry && cache.generation == generation) {
        return;
    }

    cache.builtinIndices.clear();
    cache.userIndices.clear();
    cache.externalIndices.clear();

    const auto& defs = registry.GetAll();
    for (size_t i = 0; i < defs.size(); ++i) {
        if (IsUserBlockSource(defs[i].sourceKind)) {
            cache.userIndices.push_back(i);
        }
        else if (defs[i].sourceKind == BlockSourceKind::Builtin) {
            cache.builtinIndices.push_back(i);
        }
        else {
            cache.externalIndices.push_back(i);
        }
    }

    cache.registry = &registry;
    cache.generation = generation;
}

void DrawPaletteRow(
    VoxelEditor3D& editor, size_t defIndex, const BlockDefinition& def,
    size_t selectedIdx, const MapEditorUICallbacks& callbacks, std::string* pendingActionId = nullptr) {

    const bool canEditVoxel = (def.sourceKind == BlockSourceKind::UserVoxel) &&
        static_cast<bool>(callbacks.onEditUserVoxelBlock);
    const bool canAdjustModel =
        (def.sourceKind == BlockSourceKind::UserModel || def.sourceKind == BlockSourceKind::ExternalModel) &&
        !def.defaultModelPath.empty() &&
        static_cast<bool>(callbacks.onAdjustModelBlock);

    const char* actionLabel = canEditVoxel ? "編集" : (canAdjustModel ? "調整" : nullptr);
    const auto row = ImGuiWidgets::DrawBlockDefinitionRow(
        static_cast<int>(defIndex), def, defIndex == selectedIdx, actionLabel);
    if (row.selected) {
        editor.SetSelectedBlockIndex(defIndex);
    }
    if (row.actionClicked) {
        if (pendingActionId) {
            *pendingActionId = def.id;
        }
        else if (canEditVoxel) {
            callbacks.onEditUserVoxelBlock(def.id);
        }
        else if (canAdjustModel) {
            callbacks.onAdjustModelBlock(def.id);
        }
    }
}

void DrawPlacementOrientationSection(VoxelEditor3D& editor) {
    const bool orientable = editor.IsSelectedBlockOrientable();
    if (!orientable) {
        ImGui::TextDisabled("※選択中のブロックは向き変更に非対応です");
    }

    ImGui::BeginDisabled(!orientable);
    auto facingNameGetter = [](void*, int idx) -> const char* {
        return FacingToDisplayName(static_cast<BlockFacing>(idx));
    };
    int facingIdx = static_cast<int>(editor.GetPlacementFacing());
    if (ImGui::Combo("向き", &facingIdx, facingNameGetter, nullptr, kBlockFacingCount)) {
        editor.SetPlacementFacing(static_cast<BlockFacing>(facingIdx));
    }

    ImGui::Text("回転角: %d°", QuarterTurnToDegrees(editor.GetPlacementTurn()));
    if (ImGui::Button("X +90°")) {
        editor.RotatePlacementAroundWorldAxis(RotateAxis::X, 1);
    }
    ImGui::SameLine();
    if (ImGui::Button("Y +90°")) {
        editor.RotatePlacementAroundWorldAxis(RotateAxis::Y, 1);
    }
    ImGui::SameLine();
    if (ImGui::Button("Z +90°")) {
        editor.RotatePlacementAroundWorldAxis(RotateAxis::Z, 1);
    }

    ImGui::EndDisabled();

    const bool gizmoOpen = editor.IsRotateGizmoVisible();
    const bool canToggleGizmo = orientable || editor.CanRotateCurrentSelection() || gizmoOpen;
    ImGui::BeginDisabled(!canToggleGizmo);
    const char* gizmoLabel = gizmoOpen ? "3軸回転ギズモを閉じる (R)" : "3軸回転ギズモを表示 (R)";
    if (ImGuiWidgets::DrawHighlightButton(gizmoLabel, gizmoOpen, kGizmoActiveColor)) {
        editor.ToggleRotateGizmo();
    }
    ImGui::EndDisabled();
    ImGui::Checkbox("選択時(未選択) WASD で指したブロックを回転", &editor.RotateHoveredOnWasd());
}

void DrawPaletteSection(
    VoxelEditor3D& editor,
    const FileDialogFn& openFileDialog,
    const MapEditorUICallbacks& callbacks) {

    if (!ImGui::CollapsingHeader("ブロック・向き", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    static MapPaletteCache s_cache;
    const BlockRegistry& registry = editor.GetRegistry();
    SyncPaletteCache(registry, s_cache);

    const auto& defs = registry.GetAll();
    const size_t selectedIdx = editor.GetSelectedBlockIndex();

    if (ImGui::TreeNodeEx("標準ブロック", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (size_t idx : s_cache.builtinIndices) {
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

        if (s_cache.userIndices.empty()) {
            ImGui::TextDisabled("未登録（ブロック編集タブで作成 or user_blocks へ配置）");
        }
        else {
            ImGuiWidgets::DrawCategorizedBlockGroups(
                registry,
                s_cache.userIndices,
                s_cache.userGroups,
                [&](size_t idx, const BlockDefinition& def, std::string& pendingActionId) {
                    DrawPaletteRow(editor, idx, def, selectedIdx, callbacks, &pendingActionId);
                },
                [&](const std::string& blockId) {
                    const BlockDefinition* targetDef = registry.Find(blockId);
                    if (!targetDef) {
                        return;
                    }
                    if (targetDef->sourceKind == BlockSourceKind::UserVoxel && callbacks.onEditUserVoxelBlock) {
                        callbacks.onEditUserVoxelBlock(blockId);
                    }
                    else if (targetDef->sourceKind == BlockSourceKind::UserModel && callbacks.onAdjustModelBlock) {
                        callbacks.onAdjustModelBlock(blockId);
                    }
                });
        }
        ImGui::TreePop();
    }

    if (!s_cache.externalIndices.empty()) {
        if (ImGui::TreeNodeEx("外部モデル（直接参照）", ImGuiTreeNodeFlags_DefaultOpen)) {
            for (size_t idx : s_cache.externalIndices) {
                DrawPaletteRow(editor, idx, defs[idx], selectedIdx, callbacks);
            }
            ImGui::TreePop();
        }
    }

    if (ImGui::Button("3Dモデルを直接登録...") && openFileDialog) {
        std::string path;
        if (openFileDialog(false, FileDialogKind::Model3D, path) && !path.empty()) {
            if (callbacks.onImportModelFile) {
                callbacks.onImportModelFile(path);
            }
            else {
                editor.RegisterModelBlock(path);
            }
        }
    }

    ImGui::Separator();
    DrawPlacementOrientationSection(editor);
}

void DrawGridAndIoSection(
    VoxelEditor3D& editor,
    const FileDialogFn& openFileDialog) {

    if (!ImGui::CollapsingHeader("グリッド・表示・保存", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    int layerY = editor.GetActiveLayerY();
    if (ImGui::InputInt("編集レイヤー Y", &layerY)) {
        editor.SetActiveLayerY(layerY);
    }
    EditorPanelSections::DrawCommonDisplayToggles(editor, true);
    EditorPanelSections::DrawLightingControls(editor);

    ImGui::Separator();

    if (ImGui::Button("JSON保存") && openFileDialog) {
        std::string path;
        if (openFileDialog(true, FileDialogKind::Json, path) && !path.empty()) {
            editor.SaveToJson(path);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("JSON読込") && openFileDialog) {
        std::string path;
        if (openFileDialog(false, FileDialogKind::Json, path) && !path.empty()) {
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

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog,
    const MapEditorUICallbacks& callbacks,
    float topOffsetY) {

    ImGuiWidgets::DrawRightToolsPanel(
        "3Dマップ編集ツール",
        screenWidth,
        screenHeight,
        topOffsetY,
        [&]() {
            EditorPanelSections::DrawCameraAndStatusHeader(editor);
            ImGui::Separator();

            EditorPanelSections::DrawToolAndHistorySection(editor);
            ImGui::Separator();

            EditorPanelSections::DrawSelectionAndClipboardSection(editor);
            ImGui::Separator();

            EditorPanelSections::DrawBulkFillSection(editor);
            ImGui::Separator();

            VoxelReplaceUI::DrawBlockReplaceSection(editor);
            ImGui::Separator();

            DrawPaletteSection(editor, openFileDialog, callbacks);
            ImGui::Separator();

            DrawGridAndIoSection(editor, openFileDialog);
        });
}

} // namespace VoxelEditorUI
} // namespace Core3D
