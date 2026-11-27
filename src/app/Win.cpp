#include "DxLib.h"
#include "app/Camera.h"
#include "app/Config.h"
#include "app/FileDialog.h"
#include "app/HudOverlay.h"
#include "app/InputManager.h"
#include "app/VoxelToolsPanel.h"
#include "core3d/ImGuiManager.h"
#include "core3d/VoxelEditor3D.h"
#include <imgui.h>
#include "editor/Edit.h"
#include "map/Map.h"
#include "map/MapLoad.h"
#include "map/MapOutput.h"
#include "render/AssetCatalog.h"
#include "render/EditorRenderer.h"
#include "render/ImageManager.h"
#include <string>

const int GRID_SIZE = 32;
const int WINDOW_MODE = TRUE; // ボーダレスウィンドウのためTRUEに変更

namespace {

// 全てのアセットを事前に読み込み、テクスチャアトラスを構築する
void LoadAllAssets() {
    // アトラス構築時はGetGraphSizeで即座にサイズを取得する必要があるため、一時的に同期読み込みにする
    SetUseASyncLoadFlag(FALSE);

    for (const auto& file : AssetCatalog::GetMapImageFiles()) ImageManager::Load(file);
    for (const auto& file : AssetCatalog::GetEnemyImageFiles()) ImageManager::Load(file);
    for (const auto& file : AssetCatalog::GetPlayerImageFiles()) ImageManager::Load(file);
    ImageManager::Load(AssetCatalog::GetFlagImageFile());

    // テクスチャアトラスを構築 (これを呼ばないと描画されません)
    ImageManager::BuildAtlas();

    // 非同期読み込み設定を戻す
    SetUseASyncLoadFlag(TRUE);
}

// F5: CSV 保存 / F9: CSV 読込
void HandleCsvShortcuts(StatusMessage& status) {
    if (InputManager::IsKeyPressed(KEY_INPUT_F5)) {
        std::string filename = FileDialog::Show(true);
        if (!filename.empty()) {
            status.Show(MapOutput::SaveMapToCSV(filename, Map::GetBlocks()) ? "Map Saved: " + filename : "Save Failed!");
        }
    }
    if (InputManager::IsKeyPressed(KEY_INPUT_F9)) {
        std::string filename = FileDialog::Show(false);
        if (!filename.empty()) {
            if (MapLoad::LoadMapFromCSV(filename)) {
                status.Show("Map Loaded: " + filename);
                // [重要] マップ読み込み時はチャンクキャッシュをクリアする
                EditorRenderer::Cleanup();
                EditorRenderer::Init();
            }
            else {
                status.Show("Load Failed!");
            }
        }
    }
}

// 1-5: 背景色切替
void HandleBackgroundShortcuts() {
    if (InputManager::IsKeyPressed(KEY_INPUT_1)) SetBackgroundColor(255, 0, 0);
    if (InputManager::IsKeyPressed(KEY_INPUT_2)) SetBackgroundColor(0, 0, 255);
    if (InputManager::IsKeyPressed(KEY_INPUT_3)) SetBackgroundColor(255, 255, 0);
    if (InputManager::IsKeyPressed(KEY_INPUT_4)) SetBackgroundColor(0, 128, 0);
    if (InputManager::IsKeyPressed(KEY_INPUT_5)) SetBackgroundColor(30, 30, 30);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // --- 初期化フェーズ ---
    SetUseDirect3DVersion(DX_DIRECT3D_11);
    ChangeWindowMode(WINDOW_MODE);
    SetWindowStyleMode(7);

    const int screenWidth = Config::GetWindowWidth();
    const int screenHeight = Config::GetWindowHeight();
    SetGraphMode(screenWidth, screenHeight, 32);

    if (DxLib_Init() == -1) return -1;

    Core3D::ImGuiManager::Init();

    SetMouseDispFlag(TRUE);
    SetDrawScreen(DX_SCREEN_BACK);
    SetSysCommandOffFlag(TRUE);
    SetBackgroundColor(30, 30, 30);

    SetUseASyncLoadFlag(TRUE);
    SetDrawMode(DX_DRAWMODE_BILINEAR);
    SetWaitVSyncFlag(TRUE); // 60FPS垂直同期を有効化

    Camera::Init();
    Edit::Init();
    Map::Init();

    LoadAllAssets();

    enum class EditorMode { Voxel3D, Legacy2D };
    EditorMode currentMode = EditorMode::Voxel3D;

    Core3D::VoxelEditor3D voxelEditor;
    voxelEditor.PopulateDemoBlocks();

    const Core3D::FileDialogFn fileDialogCallback = [](bool isSave, const char* filter, const char* defaultName, const char* defaultExt) {
        return FileDialog::Show(isSave, filter, defaultName, defaultExt);
    };

    StatusMessage status;
    VoxelToolsState voxelTools;

    // --- メインループ ---
    while (ProcessMessage() == 0 && CheckHitKey(KEY_INPUT_ESCAPE) == 0)
    {
        Core3D::ImGuiManager::BeginFrame();

        if (currentMode == EditorMode::Voxel3D) {
            voxelEditor.Update(
                !Core3D::ImGuiManager::WantCaptureMouse(),
                !Core3D::ImGuiManager::WantCaptureKeyboard());

            ClearDrawScreen();
            voxelEditor.RenderScene(screenWidth, screenHeight);
            voxelEditor.RenderUI(
                screenWidth,
                screenHeight,
                fileDialogCallback,
                [&]() { currentMode = EditorMode::Legacy2D; },
                []() { return Map::GetBlocks(); });
        }
        else {
            InputManager::Update();
            if (!Core3D::ImGuiManager::WantCaptureMouse()) {
                Camera::Update();
                Edit::Update(GRID_SIZE, screenWidth, screenHeight);
            }

            HandleCsvShortcuts(status);
            HandleBackgroundShortcuts();

            ClearDrawScreen();

            EditorRenderer::Draw(screenWidth, screenHeight, GRID_SIZE, Edit::GetState());

            status.Tick();
            HudOverlay::Draw(screenWidth, screenHeight, status);

            VoxelToolsPanel::Draw(screenWidth, voxelTools, status);

            ImGui::SetNextWindowPos(ImVec2(static_cast<float>(screenWidth - 260), 400.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(250.0f, 70.0f), ImGuiCond_FirstUseEver);
            if (ImGui::Begin("Editor Mode")) {
                if (ImGui::Button("Switch to 3D Voxel Mode")) {
                    currentMode = EditorMode::Voxel3D;
                }
            }
            ImGui::End();
        }

        Core3D::ImGuiManager::EndFrameAndRender();

        ScreenFlip();
    }

    // --- 終了処理 ---
    Core3D::ImGuiManager::Shutdown();
    ImageManager::ReleaseAll();
    EditorRenderer::Cleanup();
    DxLib_End();
    return 0;
}
