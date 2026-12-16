#pragma once

#include "core3d/UiScaleSettings.h"
#include <SDL3/SDL.h>
#include <cstdint>

namespace Core3D {

// Manages Dear ImGui lifecycle with official SDL3 platform + SDL_GPU3 renderer backends,
// plus deferred UI scale / font size application and persistence.
class ImGuiManager {
public:
    static bool Init();
    static void ProcessEvent(const SDL_Event& ev);
    static void BeginFrame();
    static void EndFrame();
    static void PrepareDrawData(SDL_GPUCommandBuffer* cmdBuf);
    static void RenderDrawData(SDL_GPUCommandBuffer* cmdBuf, SDL_GPURenderPass* renderPass);
    static void Shutdown();

    static bool IsInitialized();
    static bool WantCaptureMouse();
    static bool WantCaptureKeyboard();

    static UiScaleSettings GetUiSettings();
    static float GetUiScale();
    static uint64_t GetLayoutRevision();

    // Schedules new UI scale/font settings to be applied safely before the next ImGui::NewFrame().
    static void RequestUiSettings(const UiScaleSettings& settings, bool persistNow = true);
    static void StepUiScale(float delta, bool persistNow = true);
    static void ResetUiSettings(bool persistNow = true);
    static void ResetPanelLayout();

private:
    static bool s_initialized;
};

} // namespace Core3D
