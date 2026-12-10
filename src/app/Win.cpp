#include "DxLib.h"
#include "app/Config.h"
#include "app/FileDialog.h"
#include "core3d/EditorWorkspace.h"
#include "core3d/ImGuiManager.h"
#include <dxgi1_6.h>

// Hint hybrid GPU drivers (NVIDIA Optimus / AMD Switchable Graphics) to select the high-performance GPU.
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace {

constexpr int WINDOW_MODE = TRUE; // ボーダレスウィンドウ表示

bool SameLuid(const LUID& a, const LUID& b) {
    return a.LowPart == b.LowPart && a.HighPart == b.HighPart;
}

// Queries DXGI to find the highest-performance hardware adapter index in EnumAdapters1 order.
// Works across NVIDIA, AMD, Intel Arc, and single-GPU PCs; returns -1 to fall back to DxLib default.
int SelectBestD3D11AdapterIndex() {
    IDXGIFactory1* factory1 = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory1))) || !factory1) {
        return -1;
    }

    bool hasPreferredLuid = false;
    LUID preferredLuid{};
    IDXGIFactory6* factory6 = nullptr;
    if (SUCCEEDED(factory1->QueryInterface(__uuidof(IDXGIFactory6), reinterpret_cast<void**>(&factory6))) && factory6) {
        for (UINT idx = 0; ; ++idx) {
            IDXGIAdapter1* prefAdapter = nullptr;
            if (FAILED(factory6->EnumAdapterByGpuPreference(
                    idx,
                    DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                    __uuidof(IDXGIAdapter1),
                    reinterpret_cast<void**>(&prefAdapter))) || !prefAdapter) {
                break;
            }
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(prefAdapter->GetDesc1(&desc)) && (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
                preferredLuid = desc.AdapterLuid;
                hasPreferredLuid = true;
                prefAdapter->Release();
                break;
            }
            prefAdapter->Release();
        }
        factory6->Release();
    }

    int matchedPreferredIdx = -1;
    int bestFallbackIdx = -1;
    SIZE_T bestDedicatedVram = 0;
    SIZE_T bestSharedMem = 0;

    for (UINT i = 0; ; ++i) {
        IDXGIAdapter1* adapter = nullptr;
        if (FAILED(factory1->EnumAdapters1(i, &adapter)) || !adapter) {
            break;
        }
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
            if (hasPreferredLuid && SameLuid(desc.AdapterLuid, preferredLuid)) {
                matchedPreferredIdx = static_cast<int>(i);
            }
            if (bestFallbackIdx < 0 ||
                desc.DedicatedVideoMemory > bestDedicatedVram ||
                (desc.DedicatedVideoMemory == bestDedicatedVram && desc.SharedSystemMemory > bestSharedMem)) {
                bestFallbackIdx = static_cast<int>(i);
                bestDedicatedVram = desc.DedicatedVideoMemory;
                bestSharedMem = desc.SharedSystemMemory;
            }
        }
        adapter->Release();
    }

    factory1->Release();
    return (matchedPreferredIdx >= 0) ? matchedPreferredIdx : bestFallbackIdx;
}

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

    const int bestAdapterIdx = SelectBestD3D11AdapterIndex();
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
