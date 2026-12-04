#include "DxLib.h"
#include "app/Config.h"
#include "app/FileDialog.h"
#include "core3d/EditorWorkspace.h"
#include "core3d/ImGuiManager.h"

namespace {
constexpr int WINDOW_MODE = TRUE; // ボーダレスウィンドウ表示
} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // --- 初期化フェーズ ---
    SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8);
    SetMainWindowText("3Dマップエディタ");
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
    SetWaitVSyncFlag(TRUE); // 60FPS垂直同期を有効化

    {
        Core3D::EditorWorkspace workspace;
        workspace.PopulateMapDemoBlocks();

        const Core3D::FileDialogFn fileDialogCallback = [](bool isSave, const char* filter, const char* defaultName, const char* defaultExt) {
            return FileDialog::Show(isSave, filter, defaultName, defaultExt);
        };

        // --- メインループ ---
        while (ProcessMessage() == 0)
        {
            Core3D::ImGuiManager::BeginFrame();

            workspace.Update(
                !Core3D::ImGuiManager::WantCaptureMouse(),
                !Core3D::ImGuiManager::WantCaptureKeyboard());

            ClearDrawScreen();
            workspace.RenderScene(screenWidth, screenHeight);
            workspace.RenderUI(screenWidth, screenHeight, fileDialogCallback);

            Core3D::ImGuiManager::EndFrameAndRender();

            ScreenFlip();
        }
    }

    // --- 終了処理 ---
    Core3D::VoxelRenderer3D::Shutdown();
    Core3D::ImGuiManager::Shutdown();
    DxLib_End();
    return 0;
}
