#pragma once

namespace Core3D {

// Manages Dear ImGui lifecycle on top of DxLib (DirectX 11 + Win32).
class ImGuiManager {
public:
    // Call after DxLib_Init().
    static bool Init();

    // Call at the beginning of each frame before issuing ImGui widgets.
    static void BeginFrame();

    // Call right before ScreenFlip().
    static void EndFrameAndRender();

    // Call before DxLib_End().
    static void Shutdown();

    static bool IsInitialized();
    static bool WantCaptureMouse();
    static bool WantCaptureKeyboard();

private:
    static bool s_initialized;
};

} // namespace Core3D
