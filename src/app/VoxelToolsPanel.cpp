#include "app/VoxelToolsPanel.h"
#include "app/FileDialog.h"
#include "app/HudOverlay.h"
#include "core3d/MapJsonSerializer.h"
#include "editor/Edit.h"
#include "map/Map.h"
#include <imgui.h>

namespace VoxelToolsPanel {

namespace {

void DrawOrientationControls(VoxelToolsState& state) {
    ImGui::Text("Functional Block Orientation");
    const char* facingNames[] = { "North (+Z)", "East (+X)", "South (-Z)", "West (-X)", "Up (+Y)", "Down (-Y)" };
    int facingIdx = static_cast<int>(state.placementFacing);
    if (ImGui::Combo("Facing", &facingIdx, facingNames, 6)) {
        state.placementFacing = static_cast<Core3D::BlockFacing>(facingIdx);
    }
    ImGui::Text("Quarter Turn: %d deg", Core3D::QuarterTurnToDegrees(state.placementTurn));
    if (ImGui::Button("Rotate CCW (-90)")) {
        Core3D::RotateBlockCounterClockwise(state.placementFacing, state.placementTurn);
    }
    ImGui::SameLine();
    if (ImGui::Button("Rotate CW (+90)")) {
        Core3D::RotateBlockClockwise(state.placementFacing, state.placementTurn);
    }
}

void DrawVoxelIoControls(VoxelToolsState& state, StatusMessage& status) {
    if (ImGui::Button("Convert 2D -> 3D Voxel")) {
        state.voxelMap.ImportFromLegacy2D(Map::GetBlocks());
        status.Show("Converted to 3D Voxel: " + std::to_string(state.voxelMap.GetBlockCount()) + " blocks");
    }
    if (ImGui::Button("Save Voxel JSON")) {
        std::string filename = FileDialog::Show(true, FileDialog::kJsonFilter, "voxel_map.json", "json");
        if (!filename.empty()) {
            if (Core3D::MapJsonSerializer::SaveVoxelMap(filename, state.voxelMap)) {
                status.Show("Voxel JSON Saved: " + filename);
            }
            else {
                status.Show("Voxel JSON Save Failed!");
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Load Voxel JSON")) {
        std::string filename = FileDialog::Show(false, FileDialog::kJsonFilter, "voxel_map.json", "json");
        if (!filename.empty()) {
            if (Core3D::MapJsonSerializer::LoadVoxelMap(filename, state.voxelMap)) {
                status.Show("Voxel JSON Loaded: " + std::to_string(state.voxelMap.GetBlockCount()) + " blocks");
            }
            else {
                status.Show("Voxel JSON Load Failed!");
            }
        }
    }
}

void DrawModelControls(VoxelToolsState& state) {
    if (ImGui::Button("Load 3D Model (Assimp)")) {
        std::string filename = FileDialog::Show(false, FileDialog::kModelFilter, "", "fbx");
        if (!filename.empty()) {
            std::string err;
            state.previewModel = Core3D::ModelLoader::Load(filename, &err);
            if (state.previewModel) {
                state.modelLoadStatus = "Loaded: " + filename;
            }
            else {
                state.modelLoadStatus = "Error: " + err;
            }
        }
    }
    ImGui::TextWrapped("%s", state.modelLoadStatus.c_str());
    if (state.previewModel) {
        ImGui::Text("Meshes: %zu | Verts: %zu | Tris: %zu",
            state.previewModel->meshes.size(),
            state.previewModel->totalVertices,
            state.previewModel->totalTriangles);
    }
}

} // namespace

void Draw(int screenWidth, VoxelToolsState& state, StatusMessage& status) {
    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(screenWidth - 350), 10.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(340.0f, 380.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("3D Voxel Editor Tools")) {
        ImGui::Text("2D Layer: %d / %d | 2D Blocks: %zu", Edit::GetCurrentLayer() + 1, Edit::MAX_LAYERS, Map::GetBlocks().size());
        ImGui::Text("3D Voxel Blocks: %zu", state.voxelMap.GetBlockCount());
        ImGui::Separator();

        DrawOrientationControls(state);
        ImGui::Separator();
        DrawVoxelIoControls(state, status);
        ImGui::Separator();
        DrawModelControls(state);
    }
    ImGui::End();
}

} // namespace VoxelToolsPanel
