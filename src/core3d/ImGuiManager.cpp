#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ImGuiManager.h"

#include "core3d/GpuDevice.h"
#include "core3d/PathUtils.h"
#include <filesystem>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>
#include <windows.h>

namespace Core3D {

bool ImGuiManager::s_initialized = false;

namespace {

void LoadJapaneseUiFont() {
    ImGuiIO& io = ImGui::GetIO();

    wchar_t winDirBuf[MAX_PATH] = {};
    const UINT dirLen = GetWindowsDirectoryW(winDirBuf, MAX_PATH);
    const std::filesystem::path fontsDir = (dirLen > 0 && dirLen < MAX_PATH)
        ? (std::filesystem::path(winDirBuf) / L"Fonts")
        : std::filesystem::path(L"C:\\Windows\\Fonts");

    constexpr const wchar_t* kFontCandidates[] = {
        L"YuGothM.ttc",
        L"meiryo.ttc",
        L"msgothic.ttc",
    };

    for (const wchar_t* fontName : kFontCandidates) {
        const std::filesystem::path fontPath = fontsDir / fontName;
        std::error_code ec;
        if (!std::filesystem::exists(fontPath, ec) || ec) {
            continue;
        }
        const std::string fontPathUtf8 = PathUtils::WideToUtf8(fontPath.wstring());
        if (fontPathUtf8.empty()) {
            continue;
        }
        if (io.Fonts->AddFontFromFileTTF(
                fontPathUtf8.c_str(),
                16.0f,
                nullptr,
                io.Fonts->GetGlyphRangesJapanese()) != nullptr) {
            return;
        }
    }
}

} // namespace

bool ImGuiManager::Init() {
    if (s_initialized) {
        return true;
    }

    SDL_Window* window = GpuDevice::GetWindow();
    SDL_GPUDevice* device = GpuDevice::GetDevice();
    if (!window || !device) {
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGui::StyleColorsDark();
    LoadJapaneseUiFont();

    if (!ImGui_ImplSDL3_InitForSDLGPU(window)) {
        ImGui::DestroyContext();
        return false;
    }

    ImGui_ImplSDLGPU3_InitInfo initInfo{};
    initInfo.Device = device;
    initInfo.ColorTargetFormat = GpuDevice::GetSwapchainFormat();
    initInfo.MSAASamples = SDL_GPU_SAMPLECOUNT_1;
    if (!ImGui_ImplSDLGPU3_Init(&initInfo)) {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    s_initialized = true;
    return true;
}

void ImGuiManager::ProcessEvent(const SDL_Event& ev) {
    if (s_initialized) {
        ImGui_ImplSDL3_ProcessEvent(&ev);
    }
}

void ImGuiManager::BeginFrame() {
    if (!s_initialized) {
        return;
    }
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void ImGuiManager::EndFrame() {
    if (!s_initialized) {
        return;
    }
    ImGui::Render();
}

void ImGuiManager::PrepareDrawData(SDL_GPUCommandBuffer* cmdBuf) {
    if (!s_initialized || !cmdBuf) {
        return;
    }
    ImDrawData* drawData = ImGui::GetDrawData();
    if (drawData && drawData->DisplaySize.x > 0.0f && drawData->DisplaySize.y > 0.0f) {
        ImGui_ImplSDLGPU3_PrepareDrawData(drawData, cmdBuf);
    }
}

void ImGuiManager::RenderDrawData(SDL_GPUCommandBuffer* cmdBuf, SDL_GPURenderPass* renderPass) {
    if (!s_initialized || !cmdBuf || !renderPass) {
        return;
    }
    ImDrawData* drawData = ImGui::GetDrawData();
    if (drawData && drawData->DisplaySize.x > 0.0f && drawData->DisplaySize.y > 0.0f) {
        ImGui_ImplSDLGPU3_RenderDrawData(drawData, cmdBuf, renderPass);
    }
}

void ImGuiManager::Shutdown() {
    if (!s_initialized) {
        return;
    }
    s_initialized = false;
    GpuDevice::WaitIdle();
    ImGui_ImplSDL3_Shutdown();
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui::DestroyContext();
}

bool ImGuiManager::IsInitialized() {
    return s_initialized;
}

bool ImGuiManager::WantCaptureMouse() {
    if (!s_initialized) {
        return false;
    }
    const ImGuiIO& io = ImGui::GetIO();
    return io.WantCaptureMouse || ImGui::IsAnyItemActive() || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
}

bool ImGuiManager::WantCaptureKeyboard() {
    if (!s_initialized) {
        return false;
    }
    const ImGuiIO& io = ImGui::GetIO();
    return io.WantCaptureKeyboard || io.WantTextInput || ImGui::IsAnyItemActive();
}

} // namespace Core3D
