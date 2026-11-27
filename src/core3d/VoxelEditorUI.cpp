#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditorUI.h"

#include "DxLib.h"
#include <imgui.h>

namespace Core3D {
namespace VoxelEditorUI {

namespace {

void DrawToolAndHistorySection(VoxelEditor3D& editor) {
    ImGui::Text("Tool Mode (Keys: 1 / 2 / 3 / 4)");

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

    drawModeButton("1:Place", VoxelToolMode::Place);
    ImGui::SameLine();
    drawModeButton("2:Select", VoxelToolMode::Select);
    ImGui::SameLine();
    drawModeButton("3:Fill", VoxelToolMode::Fill);
    ImGui::SameLine();
    drawModeButton("4:Move", VoxelToolMode::Move);
    ImGui::SameLine();
    ImGui::BeginDisabled(editor.GetClipboard().IsEmpty());
    drawModeButton("Paste", VoxelToolMode::Paste);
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
    ImGui::TextDisabled("History: %zu Undo / %zu Redo", history.GetUndoCount(), history.GetRedoCount());
}

void DrawSelectionAndClipboardSection(VoxelEditor3D& editor) {
    const auto& sel = editor.GetSelection();
    const auto& clip = editor.GetClipboard();

    ImGui::Text("Selection & Clipboard");
    if (sel.HasSelectedBlocks()) {
        ImGui::Text("Selected Blocks: %zu", sel.GetSelectedBlockCount());
        if (auto primary = sel.GetPrimaryCoord()) {
            ImGui::SameLine();
            ImGui::TextDisabled("(Pivot: %d,%d,%d)", primary->x, primary->y, primary->z);
        }
    }
    else {
        ImGui::TextDisabled("Selected: None (Ctrl+Click / Ctrl+Shift+Click / Select Tool)");
    }

    ImGui::BeginDisabled(!sel.HasSelectedBlocks() && !sel.HasBox());
    if (ImGui::Button("Copy (Ctrl+C)")) {
        editor.CopySelection();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cut (Ctrl+X)")) {
        editor.CutSelection();
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete (Del)")) {
        editor.DeleteSelectedBlocks();
    }
    ImGui::EndDisabled();

    ImGui::BeginDisabled(clip.IsEmpty());
    if (ImGui::Button("Paste (Ctrl+V)")) {
        editor.EnterPasteMode();
    }
    ImGui::SameLine();
    if (ImGui::Button("Rot Clip -90")) {
        editor.RotateClipboard(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("Rot Clip +90")) {
        editor.RotateClipboard(true);
    }
    ImGui::EndDisabled();

    if (!clip.IsEmpty()) {
        auto dims = clip.GetDimensions();
        ImGui::TextDisabled("Clipboard: %zu blocks (%dx%dx%d)",
            clip.GetBlockCount(), dims.x, dims.y, dims.z);
    }

    if (!sel.IsEmpty()) {
        if (ImGui::SmallButton("Clear Selection")) {
            editor.ClearSelection();
        }
        if (auto box = sel.GetBoxBounds()) {
            ImGui::SameLine();
            if (ImGui::SmallButton("Send Box to Fill Tool")) {
                editor.SetFillCorners(box->min, box->max);
                editor.SetToolMode(VoxelToolMode::Fill);
            }
        }
    }
}

void DrawBulkFillSection(VoxelEditor3D& editor) {
    if (!ImGui::CollapsingHeader("Bulk Fill (Planes / Walls / Roof / Box)", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    const char* shapeNames[] = {
        "Solid Box (Cuboid)",
        "Hollow Box (Room Shell)",
        "Walls Only (4 Sides)",
        "Floor & Ceiling",
        "Plane XZ (Ground / Roof)",
        "Plane XY (Wall along X)",
        "Plane ZY (Wall along Z)"
    };
    int shapeIdx = static_cast<int>(editor.FillShape());
    if (ImGui::Combo("Shape", &shapeIdx, shapeNames, 7)) {
        editor.FillShape() = static_cast<VoxelFillShape>(shapeIdx);
    }

    ImGui::Checkbox("Auto-apply on 2nd click", &editor.FillAutoApplyOnSecondClick());

    int cornerA[3] = { editor.FillCornerA().x, editor.FillCornerA().y, editor.FillCornerA().z };
    int cornerB[3] = { editor.FillCornerB().x, editor.FillCornerB().y, editor.FillCornerB().z };
    if (ImGui::InputInt3("Corner A (X,Y,Z)", cornerA)) {
        editor.FillCornerA() = { cornerA[0], cornerA[1], cornerA[2] };
        editor.SetFillHasBothCorners(true);
    }
    if (ImGui::InputInt3("Corner B (X,Y,Z)", cornerB)) {
        editor.FillCornerB() = { cornerB[0], cornerB[1], cornerB[2] };
        editor.SetFillHasBothCorners(true);
    }

    if (auto bounds = editor.GetActiveFillBounds()) {
        auto sz = bounds->GetSize();
        ImGui::Text("Range: (%d,%d,%d) .. (%d,%d,%d) | Size: %dx%dx%d",
            bounds->min.x, bounds->min.y, bounds->min.z,
            bounds->max.x, bounds->max.y, bounds->max.z,
            sz.x, sz.y, sz.z);
    }
    else {
        ImGui::TextDisabled("Click 2 corners in Fill mode or type Corner A/B");
    }

    ImGui::BeginDisabled(!editor.GetActiveFillBounds().has_value());
    if (ImGui::Button("Apply Fill (Enter)")) {
        editor.ApplyFill();
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear Region")) {
        editor.ClearFillRegion();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reset##Fill")) {
        editor.ResetFillCorners();
    }
}

void DrawPaletteSection(VoxelEditor3D& editor, const FileDialogFn& openFileDialog) {
    if (!ImGui::CollapsingHeader("Block Palette & Orientation", ImGuiTreeNodeFlags_DefaultOpen)) {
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

    if (ImGui::Button("Register Assimp 3D Model as Block...") && openFileDialog) {
        std::string path = openFileDialog(
            false,
            "3D Models (*.fbx;*.gltf;*.glb;*.obj;*.dae)\0*.fbx;*.gltf;*.glb;*.obj;*.dae\0All Files (*.*)\0*.*\0",
            "",
            "glb");
        if (!path.empty()) {
            editor.RegisterModelBlock(path);
        }
    }

    ImGui::Separator();

    const char* facingNames[] = { "North (+Z)", "East (+X)", "South (-Z)", "West (-X)", "Up (+Y)", "Down (-Y)" };
    int facingIdx = static_cast<int>(editor.PlacementFacing());
    if (ImGui::Combo("Facing", &facingIdx, facingNames, 6)) {
        editor.PlacementFacing() = static_cast<BlockFacing>(facingIdx);
    }
    ImGui::Text("Quarter Turn: %d deg", QuarterTurnToDegrees(editor.PlacementTurn()));
    if (ImGui::Button("Rotate CCW (-90)")) {
        RotateBlockCounterClockwise(editor.PlacementFacing(), editor.PlacementTurn());
    }
    ImGui::SameLine();
    if (ImGui::Button("Rotate CW (+90)")) {
        RotateBlockClockwise(editor.PlacementFacing(), editor.PlacementTurn());
    }
    ImGui::Checkbox("R key rotates hovered block", &editor.RotateHoveredOnR());
}

void DrawGridAndIoSection(
    VoxelEditor3D& editor,
    const FileDialogFn& openFileDialog,
    const std::function<std::vector<BlockData>()>& getLegacy2DBlocks) {

    if (ImGui::CollapsingHeader("Grid, Display & Map I/O", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& opts = editor.GetRenderOptions();
        ImGui::InputInt("Active Layer Y", &editor.ActiveLayerY());
        ImGui::Checkbox("Show Grid", &opts.showGrid);
        ImGui::SameLine();
        ImGui::Checkbox("Wireframe", &opts.showWireframe);
        ImGui::Checkbox("Show Orientation Arrows", &opts.showOrientationIndicators);

        ImGui::Separator();

        if (ImGui::Button("Save Voxel JSON") && openFileDialog) {
            std::string path = openFileDialog(true, "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0", "voxel_map.json", "json");
            if (!path.empty()) {
                editor.SaveToJson(path);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Voxel JSON") && openFileDialog) {
            std::string path = openFileDialog(false, "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0", "voxel_map.json", "json");
            if (!path.empty()) {
                editor.LoadFromJson(path);
            }
        }

        if (ImGui::Button("Add Demo Blocks")) {
            editor.PopulateDemoBlocks(true);
        }
        ImGui::SameLine();
        if (ImGui::Button("Import 2D Map") && getLegacy2DBlocks) {
            editor.ImportLegacy2DBlocks(getLegacy2DBlocks());
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear")) {
            editor.ClearMap();
        }
    }
}

} // namespace

void RenderHudOverlay(const VoxelEditor3D& editor) {
    const unsigned int titleColor = GetColor(160, 220, 255);
    const unsigned int textColor = GetColor(225, 225, 225);
    int y = 10;
    const int step = 18;

    DrawFormatString(10, y, titleColor, "[3D Voxel Editor] Tool: %s", ToolModeToDisplayName(editor.GetToolMode())); y += step;
    DrawFormatString(10, y, textColor, "  Camera: Right Drag Orbit | Middle Drag Pan | Wheel Zoom | C Reset"); y += step;
    DrawFormatString(10, y, textColor, "  Tools: [1] Place | [2] Select Box | [3] Bulk Fill (Enter) | [4] Move (Drag)"); y += step;
    DrawFormatString(10, y, textColor, "  Edit: Ctrl+Click Select | Ctrl+Shift+Click Multi | Shift+Click/Del Delete"); y += step;
    DrawFormatString(10, y, textColor, "  Commands: Ctrl+C Copy | Ctrl+X Cut | Ctrl+V Paste | Ctrl+Z/Y Undo/Redo | R Rotate"); y += step;
    DrawFormatString(10, y, textColor, "  Layer Y: %d (Q/E or Down/Up) | Blocks: %zu | Selected: %zu | Clip: %zu",
        editor.GetActiveLayerY(),
        editor.GetMap().GetBlockCount(),
        editor.GetSelection().GetSelectedBlockCount(),
        editor.GetClipboard().GetBlockCount());
}

void RenderToolsWindow(
    VoxelEditor3D& editor,
    int screenWidth,
    int /*screenHeight*/,
    const FileDialogFn& openFileDialog,
    const std::function<void()>& onSwitchTo2D,
    const std::function<std::vector<BlockData>()>& getLegacy2DBlocks) {

    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(screenWidth - 380), 10.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(370.0f, 680.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin("3D Voxel Editor Tools")) {
        ImGui::End();
        return;
    }

    if (onSwitchTo2D && ImGui::Button("Switch to 2D Legacy Mode")) {
        onSwitchTo2D();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Camera (C)")) {
        editor.ResetCameraAndSelection();
    }
    ImGui::TextWrapped("Status: %s", editor.GetStatusMessage().c_str());
    ImGui::Separator();

    DrawToolAndHistorySection(editor);
    ImGui::Separator();

    DrawSelectionAndClipboardSection(editor);
    ImGui::Separator();

    DrawBulkFillSection(editor);
    ImGui::Separator();

    DrawPaletteSection(editor, openFileDialog);
    ImGui::Separator();

    DrawGridAndIoSection(editor, openFileDialog, getLegacy2DBlocks);

    ImGui::End();
}

} // namespace VoxelEditorUI
} // namespace Core3D
