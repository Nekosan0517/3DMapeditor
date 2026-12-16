#pragma once

#include <SDL3/SDL.h>

namespace Core3D {

// Manages Dear ImGui lifecycle with official SDL3 platform + SDL_GPU3 renderer backends.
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

private:
    static bool s_initialized;
};

} // namespace Core3D
