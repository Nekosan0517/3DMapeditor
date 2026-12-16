#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/GpuDevice.h"

#include <cstring>

namespace Core3D {

SDL_Window* GpuDevice::s_window = nullptr;
SDL_GPUDevice* GpuDevice::s_device = nullptr;
SDL_GPUTexture* GpuDevice::s_depthTexture = nullptr;
uint32_t GpuDevice::s_depthWidth = 0;
uint32_t GpuDevice::s_depthHeight = 0;
SDL_GPUTextureFormat GpuDevice::s_swapchainFormat = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
bool GpuDevice::s_initialized = false;

bool GpuDevice::Init(const char* title, int logicalWidth, int logicalHeight) {
    if (s_initialized) {
        return true;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return false;
    }

    const SDL_WindowFlags winFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    s_window = SDL_CreateWindow(title, logicalWidth, logicalHeight, winFlags);
    if (!s_window) {
        SDL_Quit();
        return false;
    }

#ifdef _DEBUG
    constexpr bool kDebugGpu = true;
#else
    constexpr bool kDebugGpu = false;
#endif

    // Prefer Direct3D 12 backend on Windows (accepting DXBC compiled via Windows SDK d3dcompiler).
    s_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXBC, kDebugGpu, "direct3d12");
    if (!s_device && kDebugGpu) {
        // Fallback without validation layer if D3D12 SDK debug layers are not installed on the machine.
        s_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXBC, false, "direct3d12");
    }
    if (!s_device) {
        s_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXBC, false, nullptr);
    }
    if (!s_device) {
        SDL_DestroyWindow(s_window);
        s_window = nullptr;
        SDL_Quit();
        return false;
    }

    if (!SDL_ClaimWindowForGPUDevice(s_device, s_window)) {
        SDL_DestroyGPUDevice(s_device);
        s_device = nullptr;
        SDL_DestroyWindow(s_window);
        s_window = nullptr;
        SDL_Quit();
        return false;
    }

    SDL_SetGPUSwapchainParameters(
        s_device,
        s_window,
        SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
        SDL_GPU_PRESENTMODE_VSYNC);

    s_swapchainFormat = SDL_GetGPUSwapchainTextureFormat(s_device, s_window);

    int pixW = 0;
    int pixH = 0;
    SDL_GetWindowSizeInPixels(s_window, &pixW, &pixH);
    if (pixW > 0 && pixH > 0) {
        EnsureDepthTexture(static_cast<uint32_t>(pixW), static_cast<uint32_t>(pixH));
    }

    s_initialized = true;
    return true;
}

void GpuDevice::Shutdown() {
    if (!s_initialized) {
        return;
    }
    s_initialized = false;

    if (s_device) {
        SDL_WaitForGPUIdle(s_device);
    }
    ReleaseDepthTexture();

    if (s_device && s_window) {
        SDL_ReleaseWindowFromGPUDevice(s_device, s_window);
    }
    if (s_device) {
        SDL_DestroyGPUDevice(s_device);
        s_device = nullptr;
    }
    if (s_window) {
        SDL_DestroyWindow(s_window);
        s_window = nullptr;
    }
    SDL_Quit();
}

bool GpuDevice::IsInitialized() {
    return s_initialized;
}

SDL_Window* GpuDevice::GetWindow() {
    return s_window;
}

SDL_GPUDevice* GpuDevice::GetDevice() {
    return s_device;
}

SDL_GPUTextureFormat GpuDevice::GetSwapchainFormat() {
    return s_swapchainFormat;
}

SDL_GPUTextureFormat GpuDevice::GetDepthFormat() {
    return SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
}

void* GpuDevice::GetNativeHwnd() {
    if (!s_window) {
        return nullptr;
    }
    const SDL_PropertiesID props = SDL_GetWindowProperties(s_window);
    return SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
}

void GpuDevice::GetLogicalSize(int& outWidth, int& outHeight) {
    outWidth = 0;
    outHeight = 0;
    if (s_window) {
        SDL_GetWindowSize(s_window, &outWidth, &outHeight);
    }
}

void GpuDevice::GetPixelSize(int& outWidth, int& outHeight) {
    outWidth = 0;
    outHeight = 0;
    if (s_window) {
        SDL_GetWindowSizeInPixels(s_window, &outWidth, &outHeight);
    }
}

float GpuDevice::GetDisplayScale() {
    if (!s_window) {
        return 1.0f;
    }
    const float scale = SDL_GetWindowDisplayScale(s_window);
    return (scale > 0.1f) ? scale : 1.0f;
}

void GpuDevice::ReleaseDepthTexture() {
    if (s_depthTexture && s_device) {
        SDL_ReleaseGPUTexture(s_device, s_depthTexture);
    }
    s_depthTexture = nullptr;
    s_depthWidth = 0;
    s_depthHeight = 0;
}

SDL_GPUTexture* GpuDevice::EnsureDepthTexture(uint32_t pixelWidth, uint32_t pixelHeight) {
    if (!s_device || pixelWidth == 0 || pixelHeight == 0) {
        return nullptr;
    }
    if (s_depthTexture && s_depthWidth == pixelWidth && s_depthHeight == pixelHeight) {
        return s_depthTexture;
    }

    ReleaseDepthTexture();

    SDL_GPUTextureCreateInfo texInfo{};
    texInfo.type = SDL_GPU_TEXTURETYPE_2D;
    texInfo.format = GetDepthFormat();
    texInfo.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    texInfo.width = pixelWidth;
    texInfo.height = pixelHeight;
    texInfo.layer_count_or_depth = 1;
    texInfo.num_levels = 1;
    texInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;

    s_depthTexture = SDL_CreateGPUTexture(s_device, &texInfo);
    if (s_depthTexture) {
        s_depthWidth = pixelWidth;
        s_depthHeight = pixelHeight;
    }
    return s_depthTexture;
}

void GpuDevice::WaitIdle() {
    if (s_device) {
        SDL_WaitForGPUIdle(s_device);
    }
}

SDL_GPUBuffer* GpuDevice::CreateAndUploadBuffer(
    const void* data,
    uint32_t byteSize,
    SDL_GPUBufferUsageFlags usage) {

    if (!s_device || !data || byteSize == 0) {
        return nullptr;
    }

    SDL_GPUBufferCreateInfo bufInfo{};
    bufInfo.usage = usage;
    bufInfo.size = byteSize;
    SDL_GPUBuffer* gpuBuf = SDL_CreateGPUBuffer(s_device, &bufInfo);
    if (!gpuBuf) {
        return nullptr;
    }

    SDL_GPUTransferBufferCreateInfo tbInfo{};
    tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbInfo.size = byteSize;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(s_device, &tbInfo);
    if (!transfer) {
        SDL_ReleaseGPUBuffer(s_device, gpuBuf);
        return nullptr;
    }

    void* mapped = SDL_MapGPUTransferBuffer(s_device, transfer, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(s_device, transfer);
        SDL_ReleaseGPUBuffer(s_device, gpuBuf);
        return nullptr;
    }
    std::memcpy(mapped, data, byteSize);
    SDL_UnmapGPUTransferBuffer(s_device, transfer);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(s_device);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(s_device, transfer);
        SDL_ReleaseGPUBuffer(s_device, gpuBuf);
        return nullptr;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation src{};
    src.transfer_buffer = transfer;
    src.offset = 0;
    SDL_GPUBufferRegion dst{};
    dst.buffer = gpuBuf;
    dst.offset = 0;
    dst.size = byteSize;
    SDL_UploadToGPUBuffer(copyPass, &src, &dst, false);
    SDL_EndGPUCopyPass(copyPass);

    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(s_device, transfer);
    return gpuBuf;
}

SDL_GPUTexture* GpuDevice::CreateAndUploadTexture2D(
    const void* rgbaPixels,
    uint32_t width,
    uint32_t height) {

    if (!s_device || !rgbaPixels || width == 0 || height == 0) {
        return nullptr;
    }

    SDL_GPUTextureCreateInfo texInfo{};
    texInfo.type = SDL_GPU_TEXTURETYPE_2D;
    texInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    texInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    texInfo.width = width;
    texInfo.height = height;
    texInfo.layer_count_or_depth = 1;
    texInfo.num_levels = 1;
    texInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUTexture* tex = SDL_CreateGPUTexture(s_device, &texInfo);
    if (!tex) {
        return nullptr;
    }

    const uint32_t byteSize = width * height * 4u;
    SDL_GPUTransferBufferCreateInfo tbInfo{};
    tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbInfo.size = byteSize;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(s_device, &tbInfo);
    if (!transfer) {
        SDL_ReleaseGPUTexture(s_device, tex);
        return nullptr;
    }

    void* mapped = SDL_MapGPUTransferBuffer(s_device, transfer, false);
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(s_device, transfer);
        SDL_ReleaseGPUTexture(s_device, tex);
        return nullptr;
    }
    std::memcpy(mapped, rgbaPixels, byteSize);
    SDL_UnmapGPUTransferBuffer(s_device, transfer);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(s_device);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(s_device, transfer);
        SDL_ReleaseGPUTexture(s_device, tex);
        return nullptr;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src{};
    src.transfer_buffer = transfer;
    src.offset = 0;
    src.pixels_per_row = width;
    src.rows_per_layer = height;
    SDL_GPUTextureRegion dst{};
    dst.texture = tex;
    dst.w = width;
    dst.h = height;
    dst.d = 1;
    SDL_UploadToGPUTexture(copyPass, &src, &dst, false);
    SDL_EndGPUCopyPass(copyPass);

    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(s_device, transfer);
    return tex;
}

} // namespace Core3D

