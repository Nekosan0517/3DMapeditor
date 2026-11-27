#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelEditor3D.h"

#include "DxLib.h"
#include "core3d/MapJsonSerializer.h"
#include <algorithm>
#include <filesystem>
#include <imgui.h>

namespace Core3D {

VoxelEditor3D::VoxelEditor3D() {
    m_camera.Reset();
}

void VoxelEditor3D::Update(bool allowMouseInput, bool allowKeyboardInput) {
    const int mouseButtons = GetMouseInput();
    const bool leftDown = (mouseButtons & MOUSE_INPUT_LEFT) != 0;
    const bool rightDown = (mouseButtons & MOUSE_INPUT_RIGHT) != 0;

    if (!leftDown) {
        m_suppressLeftUntilRelease = false;
    }
    if (!rightDown) {
        m_suppressRightUntilRelease = false;
    }

    if (!allowMouseInput) {
        if (leftDown) {
            m_suppressLeftUntilRelease = true;
        }
        if (rightDown) {
            m_suppressRightUntilRelease = true;
        }
    }

    const bool canUseLeftMouse = allowMouseInput && !m_suppressLeftUntilRelease;
    const bool canUseRightMouse = allowMouseInput && !m_suppressRightUntilRelease;

    // Ensure DxLib camera matrices are up-to-date before ScreenToRay() raycasting.
    m_camera.ApplyToDxLib();

    // Update hover before right-drag starts so we can pivot around hovered/selected block.
    if (allowMouseInput) {
        UpdateHoverTarget();
    }
    else {
        m_hoverHit.reset();
        m_hoverPlaceCoord.reset();
    }

    // On right mouse press, set camera orbit pivot to the selected block (or hovered block if none selected).
    if (canUseRightMouse && rightDown && !m_prevRightMouse) {
        if (m_selectedBlockCoord && !m_voxelMap.HasBlock(*m_selectedBlockCoord)) {
            m_selectedBlockCoord.reset();
        }
        if (!m_selectedBlockCoord && m_hoverHit) {
            SelectBlockAt(m_hoverHit->hitCoord);
        }
        if (m_selectedBlockCoord) {
            const float s = m_voxelMap.GetVoxelSize();
            VECTOR pivot = VGet(
                static_cast<float>(m_selectedBlockCoord->x) * s,
                static_cast<float>(m_selectedBlockCoord->y) * s,
                static_cast<float>(m_selectedBlockCoord->z) * s);
            m_camera.FocusOnPreservingPosition(pivot);
        }
    }
    m_prevRightMouse = rightDown;

    m_camera.Update(canUseRightMouse);
    m_camera.ApplyToDxLib();

    m_isDeleteModifierHeld =
        allowKeyboardInput &&
        (CheckHitKey(KEY_INPUT_LSHIFT) != 0 || CheckHitKey(KEY_INPUT_RSHIFT) != 0);
    m_isSelectModifierHeld =
        allowKeyboardInput &&
        (CheckHitKey(KEY_INPUT_LCONTROL) != 0 || CheckHitKey(KEY_INPUT_RCONTROL) != 0);

    if (allowKeyboardInput) {
        HandleKeyboardShortcuts();
    }

    if (canUseLeftMouse) {
        HandleMouseActions();
    }
    else {
        m_prevLeftMouse = leftDown;
    }
}

void VoxelEditor3D::UpdateHoverTarget() {
    int mx = 0;
    int my = 0;
    GetMousePoint(&mx, &my);

    Ray3D ray = m_camera.ScreenToRay(mx, my);
    m_hoverHit = RaycastVoxelMap(ray, m_voxelMap);

    if (m_hoverHit) {
        m_hoverPlaceCoord = m_hoverHit->adjacentCoord;
    }
    else {
        m_hoverPlaceCoord = RaycastEditPlane(
            ray,
            m_activeLayerY,
            m_voxelMap.GetVoxelSize(),
            m_renderOptions.gridHalfExtent);
    }
}

void VoxelEditor3D::HandleKeyboardShortcuts() {
    bool shiftHeld = (CheckHitKey(KEY_INPUT_LSHIFT) != 0 || CheckHitKey(KEY_INPUT_RSHIFT) != 0);

    if (IsKeyJustPressed(KEY_INPUT_R)) {
        bool clockwise = !shiftHeld;
        if (m_rotateHoveredOnR && m_hoverHit) {
            if (RotateBlockAt(m_hoverHit->hitCoord, clockwise)) {
                m_statusMessage = clockwise ? "Rotated hovered block +90 deg" : "Rotated hovered block -90 deg";
            }
        }
        else if (m_selectedBlockCoord && m_voxelMap.HasBlock(*m_selectedBlockCoord)) {
            if (RotateBlockAt(*m_selectedBlockCoord, clockwise)) {
                m_statusMessage = clockwise ? "Rotated selected block +90 deg" : "Rotated selected block -90 deg";
            }
        }
        else {
            if (clockwise) {
                RotateBlockClockwise(m_placementFacing, m_placementTurn);
            }
            else {
                RotateBlockCounterClockwise(m_placementFacing, m_placementTurn);
            }
            m_statusMessage = std::string("Placement facing: ") + FacingToString(m_placementFacing);
        }
    }

    if (IsKeyJustPressed(KEY_INPUT_Q) || IsKeyJustPressed(KEY_INPUT_DOWN)) {
        m_activeLayerY -= 1;
    }
    if (IsKeyJustPressed(KEY_INPUT_E) || IsKeyJustPressed(KEY_INPUT_UP)) {
        m_activeLayerY += 1;
    }
    if (IsKeyJustPressed(KEY_INPUT_C)) {
        ClearSelection();
        m_camera.Reset();
        m_statusMessage = "Camera & selection reset";
    }
    if (IsKeyJustPressed(KEY_INPUT_X)) {
        if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
            m_statusMessage = "Deleted hovered block";
        }
        else if (m_selectedBlockCoord && RemoveBlockAt(*m_selectedBlockCoord)) {
            m_statusMessage = "Deleted selected block";
        }
    }
}

void VoxelEditor3D::HandleMouseActions() {
    if (!IsLeftMouseJustPressed()) {
        return;
    }

    if (m_isSelectModifierHeld) {
        if (m_hoverHit) {
            SelectBlockAt(m_hoverHit->hitCoord);
            m_statusMessage = "Selected block at (" +
                std::to_string(m_hoverHit->hitCoord.x) + ", " +
                std::to_string(m_hoverHit->hitCoord.y) + ", " +
                std::to_string(m_hoverHit->hitCoord.z) + ")";
        }
        else {
            ClearSelection();
            m_statusMessage = "Selection cleared";
        }
        return;
    }

    if (m_isDeleteModifierHeld) {
        if (m_hoverHit && RemoveBlockAt(m_hoverHit->hitCoord)) {
            m_statusMessage = "Deleted block";
        }
        return;
    }

    if (m_hoverPlaceCoord) {
        PlaceBlockAt(*m_hoverPlaceCoord);
    }
}

void VoxelEditor3D::PlaceBlockAt(const VoxelCoord& coord) {
    const auto& defs = m_registry.GetAll();
    if (defs.empty()) {
        return;
    }
    size_t idx = std::min(m_selectedBlockIndex, defs.size() - 1);
    const BlockDefinition& def = defs[idx];

    VoxelBlock block;
    block.coord = coord;
    block.blockId = def.id;
    block.modelPath = def.defaultModelPath;
    block.hasOrientation = def.hasOrientation;
    if (def.hasOrientation) {
        block.facing = m_placementFacing;
        block.quarterTurn = m_placementTurn;
    }

    m_voxelMap.SetBlock(block);
    SelectBlockAt(coord);
    m_statusMessage = "Placed " + def.displayName + " at (" +
        std::to_string(coord.x) + ", " +
        std::to_string(coord.y) + ", " +
        std::to_string(coord.z) + ")";
}

bool VoxelEditor3D::RemoveBlockAt(const VoxelCoord& coord) {
    bool removed = m_voxelMap.RemoveBlock(coord);
    if (removed && m_selectedBlockCoord && *m_selectedBlockCoord == coord) {
        m_selectedBlockCoord.reset();
    }
    return removed;
}

bool VoxelEditor3D::RotateBlockAt(const VoxelCoord& coord, bool clockwise) {
    return clockwise ? m_voxelMap.RotateBlockCW(coord) : m_voxelMap.RotateBlockCCW(coord);
}

void VoxelEditor3D::SelectBlockAt(const VoxelCoord& coord) {
    if (m_voxelMap.HasBlock(coord)) {
        m_selectedBlockCoord = coord;
    }
}

void VoxelEditor3D::ClearSelection() {
    m_selectedBlockCoord.reset();
}

void VoxelEditor3D::PopulateDemoBlocks() {
    m_voxelMap.Clear();

    // 5x5 floor of stone & grass
    for (int x = -2; x <= 2; ++x) {
        for (int z = -2; z <= 2; ++z) {
            VoxelBlock floor;
            floor.coord = { x, 0, z };
            floor.blockId = ((x + z) % 2 == 0) ? "stone" : "grass";
            m_voxelMap.SetBlock(floor);
        }
    }

    // Oriented functional blocks on top (y = 1)
    VoxelBlock stairs;
    stairs.coord = { 0, 1, 0 };
    stairs.blockId = "stairs";
    stairs.hasOrientation = true;
    stairs.facing = BlockFacing::East;
    m_voxelMap.SetBlock(stairs);

    VoxelBlock sw;
    sw.coord = { -1, 1, 1 };
    sw.blockId = "switch";
    sw.hasOrientation = true;
    sw.facing = BlockFacing::South;
    m_voxelMap.SetBlock(sw);

    VoxelBlock spawner;
    spawner.coord = { 1, 1, -1 };
    spawner.blockId = "spawner";
    spawner.hasOrientation = true;
    spawner.facing = BlockFacing::Up;
    spawner.quarterTurn = BlockQuarterTurn::Deg90;
    m_voxelMap.SetBlock(spawner);

    m_statusMessage = "Populated demo voxel scene";
}

void VoxelEditor3D::RenderScene(int /*screenWidth*/, int /*screenHeight*/) {
    m_camera.ApplyToDxLib();

    VoxelRenderer3D::Begin3DPass();

    VoxelRenderer3D::DrawGrid(m_activeLayerY, m_voxelMap.GetVoxelSize(), m_renderOptions);
    VoxelRenderer3D::DrawVoxelMap(m_voxelMap, m_registry, m_modelCache, m_renderOptions);

    if (m_selectedBlockCoord && m_voxelMap.HasBlock(*m_selectedBlockCoord)) {
        VoxelRenderer3D::DrawSelectedHighlight(*m_selectedBlockCoord, m_voxelMap.GetVoxelSize());
    }

    if (m_isDeleteModifierHeld && m_hoverHit) {
        VoxelRenderer3D::DrawHoverPreview(
            m_hoverHit->hitCoord,
            BlockFacing::North,
            BlockQuarterTurn::Deg0,
            false,
            m_voxelMap.GetVoxelSize(),
            true);
    }
    else if (m_hoverPlaceCoord) {
        const auto& defs = m_registry.GetAll();
        bool hasOrient = (!defs.empty() && m_selectedBlockIndex < defs.size())
            ? defs[m_selectedBlockIndex].hasOrientation
            : false;

        VoxelRenderer3D::DrawHoverPreview(
            *m_hoverPlaceCoord,
            m_placementFacing,
            m_placementTurn,
            hasOrient,
            m_voxelMap.GetVoxelSize(),
            false);
    }

    VoxelRenderer3D::End3DPass();
    RenderHudOverlay();
}

void VoxelEditor3D::RenderHudOverlay() const {
    const unsigned int titleColor = GetColor(160, 220, 255);
    const unsigned int textColor = GetColor(225, 225, 225);
    int y = 10;
    const int step = 18;

    DrawFormatString(10, y, titleColor, "[3D Voxel Editor]"); y += step;
    DrawFormatString(10, y, textColor, "  Orbit (Pivot Selected): Right Drag | Pan: Middle Drag | Zoom: Wheel"); y += step;
    DrawFormatString(10, y, textColor, "  Place: Left Click | Select: Ctrl+Click | Delete: Shift+Click / X"); y += step;
    DrawFormatString(10, y, textColor, "  Rotate (+90/-90): R / Shift+R | Layer Y: Q/E or Down/Up | Reset: C"); y += step;
    DrawFormatString(10, y, textColor, "  Active Layer Y: %d | Blocks: %zu", m_activeLayerY, m_voxelMap.GetBlockCount());
}

void VoxelEditor3D::RenderUI(
    int screenWidth,
    int /*screenHeight*/,
    const FileDialogFn& openFileDialog,
    const std::function<void()>& onSwitchTo2D,
    const std::function<std::vector<BlockData>()>& getLegacy2DBlocks) {

    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(screenWidth - 360), 10.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(350.0f, 540.0f), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin("3D Voxel Editor Tools")) {
        ImGui::End();
        return;
    }

    if (onSwitchTo2D && ImGui::Button("Switch to 2D Legacy Mode")) {
        onSwitchTo2D();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Camera (C)")) {
        ClearSelection();
        m_camera.Reset();
        m_statusMessage = "Camera & selection reset";
    }
    if (m_selectedBlockCoord) {
        ImGui::Text("Selected Pivot: (%d, %d, %d)",
            m_selectedBlockCoord->x, m_selectedBlockCoord->y, m_selectedBlockCoord->z);
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear##Sel")) {
            ClearSelection();
        }
    }
    else {
        ImGui::TextDisabled("Selected Pivot: None (Ctrl+Click block)");
    }
    ImGui::TextWrapped("Status: %s", m_statusMessage.c_str());
    ImGui::Separator();

    // --- Block Palette ---
    ImGui::Text("Block Palette");
    const auto& defs = m_registry.GetAll();
    for (size_t i = 0; i < defs.size(); ++i) {
        const auto& def = defs[i];
        bool selected = (i == m_selectedBlockIndex);

        ImGui::PushID(static_cast<int>(i));
        ImVec4 swatch(def.color.r / 255.0f, def.color.g / 255.0f, def.color.b / 255.0f, 1.0f);
        ImGui::ColorButton("##swatch", swatch, ImGuiColorEditFlags_NoTooltip, ImVec2(14, 14));
        ImGui::SameLine();
        if (ImGui::Selectable(def.displayName.c_str(), selected)) {
            m_selectedBlockIndex = i;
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
            std::string err;
            auto loaded = m_modelCache.GetOrLoad(path, &err);
            if (loaded) {
                std::string stem = std::filesystem::path(path).stem().string();
                std::string blockId = "model_" + stem;
                m_registry.Register({ blockId, "Model: " + stem + " (Oriented)", { 230, 210, 140 }, true, path });
                m_selectedBlockIndex = m_registry.GetAll().size() - 1;
                m_statusMessage = "Registered model (" + std::to_string(loaded->totalTriangles) + " tris): " + stem;
            }
            else {
                m_statusMessage = "Model load failed: " + err;
            }
        }
    }

    ImGui::Separator();

    // --- Orientation & Simple Rotation ---
    ImGui::Text("Orientation & 90-deg Rotation");
    const char* facingNames[] = { "North (+Z)", "East (+X)", "South (-Z)", "West (-X)", "Up (+Y)", "Down (-Y)" };
    int facingIdx = static_cast<int>(m_placementFacing);
    if (ImGui::Combo("Facing", &facingIdx, facingNames, 6)) {
        m_placementFacing = static_cast<BlockFacing>(facingIdx);
    }
    ImGui::Text("Quarter Turn: %d deg", QuarterTurnToDegrees(m_placementTurn));
    if (ImGui::Button("Rotate CCW (-90)")) {
        RotateBlockCounterClockwise(m_placementFacing, m_placementTurn);
    }
    ImGui::SameLine();
    if (ImGui::Button("Rotate CW (+90)")) {
        RotateBlockClockwise(m_placementFacing, m_placementTurn);
    }
    ImGui::Checkbox("R key rotates hovered block", &m_rotateHoveredOnR);

    ImGui::Separator();

    // --- Edit Grid & Display Options ---
    ImGui::Text("Edit Grid & Display");
    ImGui::InputInt("Active Layer Y", &m_activeLayerY);
    ImGui::Checkbox("Show Grid", &m_renderOptions.showGrid);
    ImGui::SameLine();
    ImGui::Checkbox("Wireframe", &m_renderOptions.showWireframe);
    ImGui::Checkbox("Show Orientation Arrows", &m_renderOptions.showOrientationIndicators);

    ImGui::Separator();

    // --- Map I/O & Utilities ---
    ImGui::Text("Map Data (JSON / Demo)");
    if (ImGui::Button("Save Voxel JSON") && openFileDialog) {
        std::string path = openFileDialog(true, "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0", "voxel_map.json", "json");
        if (!path.empty()) {
            m_statusMessage = MapJsonSerializer::SaveVoxelMap(path, m_voxelMap)
                ? ("Saved: " + path)
                : "Failed to save Voxel JSON";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Load Voxel JSON") && openFileDialog) {
        std::string path = openFileDialog(false, "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0", "voxel_map.json", "json");
        if (!path.empty()) {
            m_statusMessage = MapJsonSerializer::LoadVoxelMap(path, m_voxelMap)
                ? ("Loaded " + std::to_string(m_voxelMap.GetBlockCount()) + " blocks")
                : "Failed to load Voxel JSON";
        }
    }

    if (ImGui::Button("Add Demo Blocks")) {
        PopulateDemoBlocks();
    }
    ImGui::SameLine();
    if (ImGui::Button("Import 2D Map") && getLegacy2DBlocks) {
        m_voxelMap.ImportFromLegacy2D(getLegacy2DBlocks());
        m_statusMessage = "Imported " + std::to_string(m_voxelMap.GetBlockCount()) + " blocks from 2D map";
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
        m_voxelMap.Clear();
        m_statusMessage = "Cleared 3D voxel map";
    }

    ImGui::End();
}

bool VoxelEditor3D::IsKeyJustPressed(int keyCode) {
    bool now = (CheckHitKey(keyCode) != 0);
    bool* prev = nullptr;

    switch (keyCode) {
        case KEY_INPUT_R:    prev = &m_prevKeyR; break;
        case KEY_INPUT_Q:    prev = &m_prevKeyQ; break;
        case KEY_INPUT_E:    prev = &m_prevKeyE; break;
        case KEY_INPUT_UP:   prev = &m_prevKeyUp; break;
        case KEY_INPUT_DOWN: prev = &m_prevKeyDown; break;
        case KEY_INPUT_C:    prev = &m_prevKeyC; break;
        case KEY_INPUT_X:    prev = &m_prevKeyX; break;
        default: return false;
    }

    bool triggered = now && !(*prev);
    *prev = now;
    return triggered;
}

bool VoxelEditor3D::IsLeftMouseJustPressed() {
    bool now = (GetMouseInput() & MOUSE_INPUT_LEFT) != 0;
    bool triggered = now && !m_prevLeftMouse;
    m_prevLeftMouse = now;
    return triggered;
}

} // namespace Core3D
