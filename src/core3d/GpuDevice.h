#pragma once

#include <SDL3/SDL.h>
#include <cstdint>

namespace Core3D {

// Owns the SDL3 window, SDL_GPUDevice (Direct3D 12 on Windows), swapchain parameters, and depth target.
class GpuDevice {
public:
    static bool Init(const char* title, int logicalWidth, int logicalHeight);
    static void Shutdown();
    static bool IsInitialized();

    static SDL_Window* GetWindow();
    static SDL_GPUDevice* GetDevice();
    static SDL_GPUTextureFormat GetSwapchainFormat();
    static SDL_GPUTextureFormat GetDepthFormat();
    static void* GetNativeHwnd();

    static void GetLogicalSize(int& outWidth, int& outHeight);
    static void GetPixelSize(int& outWidth, int& outHeight);
    static float GetDisplayScale();

    static SDL_GPUTexture* EnsureDepthTexture(uint32_t pixelWidth, uint32_t pixelHeight);
    static void WaitIdle();

    // Helper: allocates a GPU buffer and immediately uploads CPU bytes via a short-lived copy pass.
    static SDL_GPUBuffer* CreateAndUploadBuffer(
        const void* data,
        uint32_t byteSize,
        SDL_GPUBufferUsageFlags usage);

    // Helper: allocates a 2D RGBA8 texture and uploads pixel data via a short-lived copy pass.
    static SDL_GPUTexture* CreateAndUploadTexture2D(
        const void* rgbaPixels,
        uint32_t width,
        uint32_t height);

private:
    static void ReleaseDepthTexture();

    static SDL_Window* s_window;
    static SDL_GPUDevice* s_device;
    static SDL_GPUTexture* s_depthTexture;
    static uint32_t s_depthWidth;
    static uint32_t s_depthHeight;
    static SDL_GPUTextureFormat s_swapchainFormat;
    static bool s_initialized;
};

} // namespace Core3D

