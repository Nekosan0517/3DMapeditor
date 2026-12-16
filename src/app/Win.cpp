#include "DxLib.h"
#include "app/Config.h"
#include "app/FileDialog.h"
#include "app/GpuSelector.h"
#include "core3d/EditorWorkspace.h"
#include "core3d/ImGuiManager.h"
#include "core3d/VoxelRenderer3D.h"
#include "core3d/WorkspaceUI.h"

// Hint hybrid GPU drivers (NVIDIA Optimus / AMD Switchable Graphics) to select the high-performance GPU.
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace {

constexpr int WINDOW_MODE = TRUE; // ウィンドウモード表示

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // --- 初期化フェーズ ---
    SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8);
    // Disable DxLib's TSF client so ImGui's Win32 IMM32 bridge owns Japanese IME handling without conflict.
    SetUseTSFFlag(FALSE);
    SetUseIMEFlag(TRUE);
    SetMainWindowText("3Dマップエディタ");
    SetUseDirect3DVersion(DX_DIRECT3D_11);
    ChangeWindowMode(WINDOW_MODE);
    SetWindowStyleMode(7);

    const int screenWidth = Config::GetWindowWidth();
    const int screenHeight = Config::GetWindowHeight();
    SetGraphMode(screenWidth, screenHeight, 32);

    const int bestAdapterIdx = GpuSelector::SelectBestD3D11AdapterIndex();
    if (bestAdapterIdx >= 0) {
        SetUseDirect3D11AdapterIndex(bestAdapterIdx);
    }
    if (DxLib_Init() == -1) {
        if (bestAdapterIdx >= 0) {
            SetUseDirect3D11AdapterIndex(-1);
            if (DxLib_Init() == -1) return -1;
        }
        else {
            return -1;
        }
    }

    if (!Core3D::ImGuiManager::Init()) {
        DxLib_End();
        return -1;
    }

    SetMouseDispFlag(TRUE);
    SetDrawScreen(DX_SCREEN_BACK);
    SetSysCommandOffFlag(TRUE);
    SetBackgroundColor(30, 30, 30);
    SetWaitVSyncFlag(TRUE); // 60FPS垂直同期を有効化

    {
        Core3D::EditorWorkspace workspace;
        workspace.PopulateMapDemoBlocks();

        const Core3D::FileDialogFn fileDialogCallback =
            [&workspace](bool isSave, Core3D::FileDialogKind kind, std::string& outPath) {
                const bool ok = FileDialog::Show(isSave, kind, outPath);
                workspace.SyncActiveInputAfterModal();
                return ok;
            };

        // --- メインループ ---
        while (ProcessMessage() == 0)
        {
            Core3D::ImGuiManager::BeginFrame();

            workspace.Update(
                !Core3D::ImGuiManager::WantCaptureMouse(),
                !Core3D::ImGuiManager::WantCaptureKeyboard());

            ClearDrawScreen();
            workspace.RenderScene();
            Core3D::WorkspaceUI::Render(workspace, screenWidth, screenHeight, fileDialogCallback);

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
