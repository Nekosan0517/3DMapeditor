#pragma once

#include "core3d/Math3D.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <unordered_map>

namespace Core3D {

struct MeshVSUniforms {
    Mat4 viewProj = Mat4Identity();
    Mat4 world = Mat4Identity();
    Vec4 tintColor{ 1.0f, 1.0f, 1.0f, 1.0f };
};

struct MeshPSUniforms {
    Vec4 ambient{ 0.65f, 0.65f, 0.67f, 1.0f }; // rgb = global ambient, a = lightingEnabled (0 or 1)
    Vec4 lightDir[3]{};                        // xyz = light travel direction (matching DxLib)
    Vec4 lightCol[3]{};                        // rgb = diffuse intensity
};

struct LineVSUniforms {
    Mat4 viewProj = Mat4Identity();
    Vec4 tintColor{ 1.0f, 1.0f, 1.0f, 1.0f };
};

struct PipelineKey {
    bool isLine = false;
    bool depthTest = true;
    bool depthWrite = true;
    bool backCull = true;
    bool alphaBlend = false;

    uint32_t Pack() const noexcept {
        return (isLine ? 1u : 0u) |
               (depthTest ? 2u : 0u) |
               (depthWrite ? 4u : 0u) |
               (backCull ? 8u : 0u) |
               (alphaBlend ? 16u : 0u);
    }
};

// Compiles built-in HLSL shaders to DXBC (SM 5.1), caches SDL_GPU pipelines, and owns shared textures/samplers.
class GpuShaders {
public:
    static bool Init();
    static void Shutdown();
    static bool IsInitialized();

    static SDL_GPUGraphicsPipeline* GetPipeline(const PipelineKey& key);
    static SDL_GPUTexture* GetWhiteTexture();
    static SDL_GPUTexture* GetWireframeTexture();
    static SDL_GPUSampler* GetLinearSampler();

    static MeshPSUniforms BuildLightingUniforms(float ambientBrightness, bool lightingEnabled);

private:
    static SDL_GPUShader* CompileHlslShader(
        const char* source,
        const char* entryPoint,
        const char* profile,
        SDL_GPUShaderStage stage,
        uint32_t numSamplers,
        uint32_t numUniformBuffers);

    static bool CreateSharedTextures();

    static SDL_GPUShader* s_meshVS;
    static SDL_GPUShader* s_meshPS;
    static SDL_GPUShader* s_lineVS;
    static SDL_GPUShader* s_linePS;
    static SDL_GPUTexture* s_whiteTex;
    static SDL_GPUTexture* s_wireframeTex;
    static SDL_GPUSampler* s_linearSampler;
    static std::unordered_map<uint32_t, SDL_GPUGraphicsPipeline*> s_pipelines;
    static bool s_initialized;
};

} // namespace Core3D

