#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "app/Config.h"
#include "app/FileDialog.h"
#include "core3d/BlockEditorAutomation.h"
#include "core3d/EditorWorkspace.h"
#include "core3d/GpuDevice.h"
#include "core3d/GpuShaders.h"
#include "core3d/ImGuiManager.h"
#include "core3d/ImGuiWidgets.h"
#include "core3d/PathUtils.h"
#include "core3d/PlatformInput.h"
#include "core3d/RenderQueue3D.h"
#include "core3d/VoxelRenderer3D.h"
#include "core3d/WorkspaceUI.h"
#include <SDL3/SDL.h>
#include <windows.h>
#include <shellapi.h>
#include <string>

// Hint hybrid GPU drivers (NVIDIA Optimus / AMD Switchable Graphics) to select the high-performance GPU.
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    // --- 初期化フェーズ ---
    const int initWidth = Config::GetWindowWidth();
    const int initHeight = Config::GetWindowHeight();
    if (!Core3D::GpuDevice::Init("3Dマップエディタ", initWidth, initHeight)) {
        return -1;
    }
    if (!Core3D::GpuShaders::Init()) {
        Core3D::GpuDevice::Shutdown();
        return -1;
    }
    if (!Core3D::ImGuiManager::Init()) {
        Core3D::GpuShaders::Shutdown();
        Core3D::GpuDevice::Shutdown();
        return -1;
    }

    {
        Core3D::EditorWorkspace workspace;
        workspace.PopulateMapDemoBlocks();

        Core3D::BlockEditorAutomation blockAutomation;
        {
            int argc = 0;
            if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
                for (int i = 1; i + 1 < argc; ++i) {
                    if (wcscmp(argv[i], L"--block-script") == 0) {
                        const std::string scriptPath = Core3D::PathUtils::WideToUtf8(argv[i + 1]);
                        std::string err;
                        if (blockAutomation.LoadFromFile(scriptPath, &err)) {
                            blockAutomation.Start(workspace);
                        } else {
                            workspace.GetActiveEditor().SetStatusMessage("自動スクリプト読込失敗: " + err);
                        }
                        break;
                    }
                }
                LocalFree(argv);
            }
        }

        const Core3D::FileDialogFn fileDialogCallback =
            [&workspace](bool isSave, Core3D::FileDialogKind kind, std::string& outPath) {
                const bool ok = FileDialog::Show(isSave, kind, outPath);
                workspace.SyncActiveInputAfterModal();
                return ok;
            };

        SDL_GPUDevice* gpuDev = Core3D::GpuDevice::GetDevice();
        SDL_Window* window = Core3D::GpuDevice::GetWindow();

        // --- メインループ ---
        while (!Core3D::PlatformInput::IsQuitRequested())
        {
            Core3D::PlatformInput::BeginFrame();
            SDL_Event ev{};
            while (SDL_PollEvent(&ev)) {
                Core3D::ImGuiManager::ProcessEvent(ev);
                Core3D::PlatformInput::ProcessEvent(ev);
            }
            if (Core3D::PlatformInput::IsQuitRequested()) {
                break;
            }
            if (Core3D::PlatformInput::ConsumeFocusLost()) {
                workspace.SyncActiveInputAfterModal();
            }

            if (Core3D::PlatformInput::IsMinimized()) {
                SDL_Delay(16);
                continue;
            }

            int logicalW = 0;
            int logicalH = 0;
            Core3D::GpuDevice::GetLogicalSize(logicalW, logicalH);
            if (logicalW <= 0 || logicalH <= 0) {
                SDL_Delay(16);
                continue;
            }

            // 1. ImGui & アプリ更新
            Core3D::ImGuiManager::BeginFrame();

            workspace.Update(
                !Core3D::ImGuiManager::WantCaptureMouse(),
                !Core3D::ImGuiManager::WantCaptureKeyboard());
            blockAutomation.Update(workspace);

            // 2. 3D シーン記録 (Record フェーズ) & UI 構築
            Core3D::RenderQueue3D::ClearFrame();
            workspace.RenderScene();
            Core3D::WorkspaceUI::Render(workspace, logicalW, logicalH, fileDialogCallback);
            blockAutomation.RenderMonitorWindow(logicalW, logicalH, Core3D::ImGuiWidgets::Scaled(48.0f));
            Core3D::ImGuiManager::EndFrame();

            // 3. GPU コマンドバッファ取得 & スワップチェーン取得
            SDL_GPUCommandBuffer* cmdBuf = SDL_AcquireGPUCommandBuffer(gpuDev);
            if (!cmdBuf) {
                continue;
            }

            SDL_GPUTexture* swapchainTex = nullptr;
            Uint32 swapW = 0;
            Uint32 swapH = 0;
            if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmdBuf, window, &swapchainTex, &swapW, &swapH)) {
                SDL_SubmitGPUCommandBuffer(cmdBuf);
                continue;
            }

            if (swapchainTex && swapW > 0 && swapH > 0) {
                SDL_GPUTexture* depthTex = Core3D::GpuDevice::EnsureDepthTexture(swapW, swapH);

                // Phase A: Upload / CopyPass (RenderPass 開始前に全動的データと ImGui 頂点を転送)
                Core3D::RenderQueue3D::UploadFrameData(cmdBuf);
                Core3D::ImGuiManager::PrepareDrawData(cmdBuf);

                // Phase B: 3D シーン RenderPass (Color Clear + Depth Clear)
                SDL_GPUColorTargetInfo colorTarget{};
                colorTarget.texture = swapchainTex;
                colorTarget.clear_color = SDL_FColor{ 30.0f / 255.0f, 30.0f / 255.0f, 30.0f / 255.0f, 1.0f };
                colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
                colorTarget.store_op = SDL_GPU_STOREOP_STORE;

                SDL_GPUDepthStencilTargetInfo depthTarget{};
                depthTarget.texture = depthTex;
                depthTarget.clear_depth = 1.0f;
                depthTarget.load_op = SDL_GPU_LOADOP_CLEAR;
                depthTarget.store_op = SDL_GPU_STOREOP_DONT_CARE;
                depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
                depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

                SDL_GPURenderPass* scenePass = SDL_BeginGPURenderPass(
                    cmdBuf,
                    &colorTarget,
                    1,
                    depthTex ? &depthTarget : nullptr);
                if (scenePass) {
                    SDL_GPUViewport vp{};
                    vp.x = 0.0f;
                    vp.y = 0.0f;
                    vp.w = static_cast<float>(swapW);
                    vp.h = static_cast<float>(swapH);
                    vp.min_depth = 0.0f;
                    vp.max_depth = 1.0f;
                    SDL_SetGPUViewport(scenePass, &vp);
                    Core3D::RenderQueue3D::ExecuteRenderPass(cmdBuf, scenePass);
                    SDL_EndGPURenderPass(scenePass);
                }

                // Phase C: ImGui RenderPass (Color Load, Depth なし)
                SDL_GPUColorTargetInfo uiColorTarget{};
                uiColorTarget.texture = swapchainTex;
                uiColorTarget.load_op = SDL_GPU_LOADOP_LOAD;
                uiColorTarget.store_op = SDL_GPU_STOREOP_STORE;
                SDL_GPURenderPass* uiPass = SDL_BeginGPURenderPass(cmdBuf, &uiColorTarget, 1, nullptr);
                if (uiPass) {
                    Core3D::ImGuiManager::RenderDrawData(cmdBuf, uiPass);
                    SDL_EndGPURenderPass(uiPass);
                }
            }

            SDL_SubmitGPUCommandBuffer(cmdBuf);
        }

        Core3D::GpuDevice::WaitIdle();
    }

    // --- 終了処理 ---
    Core3D::VoxelRenderer3D::Shutdown();
    Core3D::ImGuiManager::Shutdown();
    Core3D::GpuShaders::Shutdown();
    Core3D::GpuDevice::Shutdown();
    return 0;
}
