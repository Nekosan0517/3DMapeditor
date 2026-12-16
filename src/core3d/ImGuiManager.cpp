#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ImGuiManager.h"

#include "core3d/GpuDevice.h"
#include "core3d/PathUtils.h"
#include <cmath>
#include <filesystem>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>
#include <string>
#include <windows.h>

static_assert(IMGUI_VERSION_NUM >= 19200, "Dynamic font scaling requires Dear ImGui 1.92+.");

namespace Core3D {

bool ImGuiManager::s_initialized = false;

namespace {

ImGuiStyle s_baseStyle{};
UiScaleSettings s_appliedSettings{};
UiScaleSettings s_pendingSettings{};
bool s_hasPendingSettings = false;
bool s_pendingPersist = false;
bool s_settingsDirty = false;
uint64_t s_layoutRevision = 1;

std::string FindJapaneseFontPathUtf8() {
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
        if (!fontPathUtf8.empty()) {
            return fontPathUtf8;
        }
    }
    return {};
}

void LoadJapaneseUiFont() {
    ImGuiIO& io = ImGui::GetIO();
    const std::string fontPathUtf8 = FindJapaneseFontPathUtf8();
    if (!fontPathUtf8.empty()) {
        if (io.Fonts->AddFontFromFileTTF(fontPathUtf8.c_str(), UiScaleSettings::kBaseFontSizePx) != nullptr) {
            return;
        }
    }
    io.Fonts->AddFontDefault();
}

void ApplyStyleFromSettings(const UiScaleSettings& settings) {
    ImGuiStyle& style = ImGui::GetStyle();
    style = s_baseStyle;
    style.ScaleAllSizes(settings.uiScale);
    style.FontSizeBase = UiScaleSettings::kBaseFontSizePx;
    style.FontScaleMain = settings.uiScale;
    style.FontScaleDpi = 1.0f;
}

void ApplyPendingSettingsBeforeFrame() {
    if (!s_hasPendingSettings) {
        return;
    }

    const UiScaleSettings target = s_pendingSettings.Sanitized();
    const bool changed = !target.NearlyEquals(s_appliedSettings);
    const bool persistNow = s_pendingPersist;
    s_hasPendingSettings = false;
    s_pendingPersist = false;

    if (changed) {
        s_appliedSettings = target;
        s_settingsDirty = true;
        ++s_layoutRevision;
        ApplyStyleFromSettings(s_appliedSettings);
    }

    if (persistNow && s_settingsDirty) {
        SaveUiScaleSettings(s_appliedSettings);
        s_settingsDirty = false;
    }
}

void HandleUiScaleShortcuts(const SDL_Event& ev) {
    if (ev.type != SDL_EVENT_KEY_DOWN) {
        return;
    }
    const SDL_Keymod mods = ev.key.mod;
    if ((mods & SDL_KMOD_CTRL) == 0 || (mods & SDL_KMOD_ALT) != 0) {
        return;
    }
    if (ImGui::GetIO().WantTextInput) {
        return;
    }

    const SDL_Keycode key = ev.key.key;
    const SDL_Scancode sc = ev.key.scancode;
    if (key == SDLK_PLUS || key == SDLK_KP_PLUS || key == SDLK_EQUALS ||
        sc == SDL_SCANCODE_EQUALS || sc == SDL_SCANCODE_KP_PLUS) {
        ImGuiManager::StepUiScale(UiScaleSettings::kUiScaleStep, true);
    }
    else if (key == SDLK_MINUS || key == SDLK_KP_MINUS ||
        sc == SDL_SCANCODE_MINUS || sc == SDL_SCANCODE_KP_MINUS) {
        ImGuiManager::StepUiScale(-UiScaleSettings::kUiScaleStep, true);
    }
    else if (key == SDLK_0 || key == SDLK_KP_0) {
        ImGuiManager::ResetUiSettings(true);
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
    s_baseStyle = ImGui::GetStyle();
    s_appliedSettings = LoadUiScaleSettings();
    s_pendingSettings = s_appliedSettings;
    s_hasPendingSettings = false;
    s_pendingPersist = false;
    s_settingsDirty = false;
    s_layoutRevision = 1;

    LoadJapaneseUiFont();
    ApplyStyleFromSettings(s_appliedSettings);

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
    if (!s_initialized) {
        return;
    }
    ImGui_ImplSDL3_ProcessEvent(&ev);
    HandleUiScaleShortcuts(ev);
}

void ImGuiManager::BeginFrame() {
    if (!s_initialized) {
        return;
    }
    ApplyPendingSettingsBeforeFrame();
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
    if (s_settingsDirty) {
        SaveUiScaleSettings(s_appliedSettings);
        s_settingsDirty = false;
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

UiScaleSettings ImGuiManager::GetUiSettings() {
    return s_hasPendingSettings ? s_pendingSettings : s_appliedSettings;
}

float ImGuiManager::GetUiScale() {
    return s_appliedSettings.uiScale;
}

uint64_t ImGuiManager::GetLayoutRevision() {
    return s_layoutRevision;
}

void ImGuiManager::RequestUiSettings(const UiScaleSettings& settings, bool persistNow) {
    s_pendingSettings = settings.Sanitized();
    s_hasPendingSettings = true;
    s_pendingPersist = s_pendingPersist || persistNow;
}

void ImGuiManager::StepUiScale(float delta, bool persistNow) {
    UiScaleSettings next = GetUiSettings();
    next.uiScale = std::round((next.uiScale + delta) * 20.0f) / 20.0f;
    RequestUiSettings(next, persistNow);
}

void ImGuiManager::ResetUiSettings(bool persistNow) {
    RequestUiSettings(UiScaleSettings{}, persistNow);
}

void ImGuiManager::ResetPanelLayout() {
    ++s_layoutRevision;
}

} // namespace Core3D
