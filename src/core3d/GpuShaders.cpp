#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/GpuShaders.h"

#include "core3d/GpuDevice.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <d3dcompiler.h>
#include <vector>
#include <wrl/client.h>

namespace Core3D {

SDL_GPUShader* GpuShaders::s_meshVS = nullptr;
SDL_GPUShader* GpuShaders::s_meshPS = nullptr;
SDL_GPUShader* GpuShaders::s_lineVS = nullptr;
SDL_GPUShader* GpuShaders::s_linePS = nullptr;
SDL_GPUTexture* GpuShaders::s_whiteTex = nullptr;
SDL_GPUTexture* GpuShaders::s_wireframeTex = nullptr;
SDL_GPUSampler* GpuShaders::s_linearSampler = nullptr;
std::unordered_map<uint32_t, SDL_GPUGraphicsPipeline*> GpuShaders::s_pipelines;
bool GpuShaders::s_initialized = false;

namespace {

constexpr const char* kMeshVsHlsl = R"hlsl(
cbuffer MeshVSConstants : register(b0, space1) {
    column_major float4x4 uViewProj;
    column_major float4x4 uWorld;
    float4 uTintColor;
};

struct VSIn {
    float3 pos  : TEXCOORD0;
    float3 norm : TEXCOORD1;
    float4 col  : TEXCOORD2;
    float2 uv   : TEXCOORD3;
};

struct VSOut {
    float4 pos      : SV_POSITION;
    float3 worldNrm : TEXCOORD0;
    float4 color    : TEXCOORD1;
    float2 uv       : TEXCOORD2;
};

VSOut VSMain(VSIn inp) {
    VSOut o;
    float4 wp = mul(uWorld, float4(inp.pos, 1.0f));
    o.pos = mul(uViewProj, wp);
    o.worldNrm = mul((float3x3)uWorld, inp.norm);
    o.color = inp.col * uTintColor;
    o.uv = inp.uv;
    return o;
}
)hlsl";

constexpr const char* kMeshPsHlsl = R"hlsl(
Texture2D uTex : register(t0, space2);
SamplerState uSampler : register(s0, space2);

cbuffer MeshPSConstants : register(b0, space3) {
    float4 uAmbient;
    float4 uLightDir[3];
    float4 uLightCol[3];
};

struct PSIn {
    float4 pos      : SV_POSITION;
    float3 worldNrm : TEXCOORD0;
    float4 color    : TEXCOORD1;
    float2 uv       : TEXCOORD2;
};

float4 PSMain(PSIn inp) : SV_TARGET {
    float4 texCol = uTex.Sample(uSampler, inp.uv);
    float4 baseCol = inp.color * texCol;
    if (uAmbient.a > 0.5f) {
        float nLen = length(inp.worldNrm);
        float3 n = (nLen > 1e-5f) ? (inp.worldNrm / nLen) : float3(0.0f, 1.0f, 0.0f);
        float3 lit = uAmbient.rgb;
        [unroll]
        for (int i = 0; i < 3; ++i) {
            float ndl = saturate(dot(n, -uLightDir[i].xyz));
            lit += ndl * uLightCol[i].rgb;
        }
        baseCol.rgb *= saturate(lit);
    }
    return baseCol;
}
)hlsl";

constexpr const char* kLineVsHlsl = R"hlsl(
cbuffer LineVSConstants : register(b0, space1) {
    column_major float4x4 uViewProj;
    float4 uTintColor;
};

struct VSIn {
    float3 pos : TEXCOORD0;
    float4 col : TEXCOORD1;
};

struct VSOut {
    float4 pos   : SV_POSITION;
    float4 color : TEXCOORD0;
};

VSOut VSMain(VSIn inp) {
    VSOut o;
    o.pos = mul(uViewProj, float4(inp.pos, 1.0f));
    o.color = inp.col * uTintColor;
    return o;
}
)hlsl";

constexpr const char* kLinePsHlsl = R"hlsl(
struct PSIn {
    float4 pos   : SV_POSITION;
    float4 color : TEXCOORD0;
};

float4 PSMain(PSIn inp) : SV_TARGET {
    return inp.color;
}
)hlsl";

} // namespace

SDL_GPUShader* GpuShaders::CompileHlslShader(
    const char* source,
    const char* entryPoint,
    const char* profile,
    SDL_GPUShaderStage stage,
    uint32_t numSamplers,
    uint32_t numUniformBuffers) {

    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (!dev || !source) {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<ID3DBlob> bytecode;
    Microsoft::WRL::ComPtr<ID3DBlob> errors;
    const UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
    const HRESULT hr = D3DCompile(
        source,
        std::strlen(source),
        nullptr,
        nullptr,
        nullptr,
        entryPoint,
        profile,
        flags,
        0,
        &bytecode,
        &errors);
    if (FAILED(hr) || !bytecode) {
        if (errors) {
            SDL_Log("HLSL compile error (%s): %s", profile, static_cast<const char*>(errors->GetBufferPointer()));
        }
        return nullptr;
    }

    SDL_GPUShaderCreateInfo info{};
    info.code_size = bytecode->GetBufferSize();
    info.code = static_cast<const Uint8*>(bytecode->GetBufferPointer());
    info.entrypoint = entryPoint;
    info.format = SDL_GPU_SHADERFORMAT_DXBC;
    info.stage = stage;
    info.num_samplers = numSamplers;
    info.num_uniform_buffers = numUniformBuffers;
    return SDL_CreateGPUShader(dev, &info);
}

bool GpuShaders::CreateSharedTextures() {
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (!dev) {
        return false;
    }

    const uint8_t whitePx[4] = { 255, 255, 255, 255 };
    s_whiteTex = GpuDevice::CreateAndUploadTexture2D(whitePx, 1, 1);
    if (!s_whiteTex) {
        return false;
    }

    constexpr uint32_t kTexSize = 128;
    constexpr int kBorderPx = 3;
    std::vector<uint8_t> pixels(static_cast<size_t>(kTexSize) * kTexSize * 4u);
    for (uint32_t y = 0; y < kTexSize; ++y) {
        const int dy = static_cast<int>((y < kTexSize - 1 - y) ? y : (kTexSize - 1 - y));
        for (uint32_t x = 0; x < kTexSize; ++x) {
            const int dx = static_cast<int>((x < kTexSize - 1 - x) ? x : (kTexSize - 1 - x));
            const int edgeDist = (dx < dy) ? dx : dy;
            const size_t idx = (static_cast<size_t>(y) * kTexSize + x) * 4u;
            if (edgeDist < kBorderPx) {
                pixels[idx + 0] = 42;
                pixels[idx + 1] = 42;
                pixels[idx + 2] = 48;
                pixels[idx + 3] = 255;
            }
            else if (edgeDist == kBorderPx) {
                pixels[idx + 0] = 145;
                pixels[idx + 1] = 145;
                pixels[idx + 2] = 152;
                pixels[idx + 3] = 255;
            }
            else {
                pixels[idx + 0] = 255;
                pixels[idx + 1] = 255;
                pixels[idx + 2] = 255;
                pixels[idx + 3] = 255;
            }
        }
    }
    s_wireframeTex = GpuDevice::CreateAndUploadTexture2D(pixels.data(), kTexSize, kTexSize);
    if (!s_wireframeTex) {
        return false;
    }

    SDL_GPUSamplerCreateInfo sampInfo{};
    sampInfo.min_filter = SDL_GPU_FILTER_LINEAR;
    sampInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sampInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    s_linearSampler = SDL_CreateGPUSampler(dev, &sampInfo);
    return s_linearSampler != nullptr;
}

bool GpuShaders::Init() {
    if (s_initialized) {
        return true;
    }

    s_meshVS = CompileHlslShader(kMeshVsHlsl, "VSMain", "vs_5_1", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    s_meshPS = CompileHlslShader(kMeshPsHlsl, "PSMain", "ps_5_1", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
    s_lineVS = CompileHlslShader(kLineVsHlsl, "VSMain", "vs_5_1", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    s_linePS = CompileHlslShader(kLinePsHlsl, "PSMain", "ps_5_1", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);

    if (!s_meshVS || !s_meshPS || !s_lineVS || !s_linePS || !CreateSharedTextures()) {
        Shutdown();
        return false;
    }

    s_initialized = true;
    return true;
}

void GpuShaders::Shutdown() {
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (dev) {
        for (auto& [k, pipe] : s_pipelines) {
            if (pipe) {
                SDL_ReleaseGPUGraphicsPipeline(dev, pipe);
            }
        }
        if (s_linearSampler) SDL_ReleaseGPUSampler(dev, s_linearSampler);
        if (s_wireframeTex) SDL_ReleaseGPUTexture(dev, s_wireframeTex);
        if (s_whiteTex) SDL_ReleaseGPUTexture(dev, s_whiteTex);
        if (s_linePS) SDL_ReleaseGPUShader(dev, s_linePS);
        if (s_lineVS) SDL_ReleaseGPUShader(dev, s_lineVS);
        if (s_meshPS) SDL_ReleaseGPUShader(dev, s_meshPS);
        if (s_meshVS) SDL_ReleaseGPUShader(dev, s_meshVS);
    }
    s_pipelines.clear();
    s_linearSampler = nullptr;
    s_wireframeTex = nullptr;
    s_whiteTex = nullptr;
    s_linePS = nullptr;
    s_lineVS = nullptr;
    s_meshPS = nullptr;
    s_meshVS = nullptr;
    s_initialized = false;
}

bool GpuShaders::IsInitialized() {
    return s_initialized;
}

SDL_GPUGraphicsPipeline* GpuShaders::GetPipeline(const PipelineKey& key) {
    if (!s_initialized) {
        return nullptr;
    }
    const uint32_t packed = key.Pack();
    if (auto it = s_pipelines.find(packed); it != s_pipelines.end()) {
        return it->second;
    }

    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (!dev) {
        return nullptr;
    }

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = key.isLine ? s_lineVS : s_meshVS;
    info.fragment_shader = key.isLine ? s_linePS : s_meshPS;
    info.primitive_type = key.isLine ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;

    SDL_GPUVertexBufferDescription vbDesc{};
    vbDesc.slot = 0;
    vbDesc.pitch = key.isLine ? static_cast<Uint32>(sizeof(LineVertex3D)) : static_cast<Uint32>(sizeof(Vertex3D));
    vbDesc.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute meshAttrs[4]{};
    SDL_GPUVertexAttribute lineAttrs[2]{};
    if (key.isLine) {
        lineAttrs[0] = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(LineVertex3D, pos)) };
        lineAttrs[1] = { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, static_cast<Uint32>(offsetof(LineVertex3D, color)) };
        info.vertex_input_state.vertex_attributes = lineAttrs;
        info.vertex_input_state.num_vertex_attributes = 2;
    }
    else {
        meshAttrs[0] = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(Vertex3D, pos)) };
        meshAttrs[1] = { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(Vertex3D, norm)) };
        meshAttrs[2] = { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, static_cast<Uint32>(offsetof(Vertex3D, dif)) };
        meshAttrs[3] = { 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(Vertex3D, u)) };
        info.vertex_input_state.vertex_attributes = meshAttrs;
        info.vertex_input_state.num_vertex_attributes = 4;
    }
    info.vertex_input_state.vertex_buffer_descriptions = &vbDesc;
    info.vertex_input_state.num_vertex_buffers = 1;

    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = (!key.isLine && key.backCull) ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;

    info.depth_stencil_state.enable_depth_test = key.depthTest;
    info.depth_stencil_state.enable_depth_write = key.depthWrite;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;

    SDL_GPUColorTargetDescription colorDesc{};
    colorDesc.format = GpuDevice::GetSwapchainFormat();
    if (key.alphaBlend) {
        colorDesc.blend_state.enable_blend = true;
        colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
    info.target_info.color_target_descriptions = &colorDesc;
    info.target_info.num_color_targets = 1;
    info.target_info.has_depth_stencil_target = true;
    info.target_info.depth_stencil_format = GpuDevice::GetDepthFormat();

    SDL_GPUGraphicsPipeline* pipe = SDL_CreateGPUGraphicsPipeline(dev, &info);
    if (pipe) {
        s_pipelines.emplace(packed, pipe);
    }
    return pipe;
}

SDL_GPUTexture* GpuShaders::GetWhiteTexture() { return s_whiteTex; }
SDL_GPUTexture* GpuShaders::GetWireframeTexture() { return s_wireframeTex; }
SDL_GPUSampler* GpuShaders::GetLinearSampler() { return s_linearSampler; }

MeshPSUniforms GpuShaders::BuildLightingUniforms(float ambientBrightness, bool lightingEnabled) {
    const float b = std::clamp(ambientBrightness, 0.05f, 1.0f);
    const float gAmb = 0.06f + 0.52f * b;
    const float mAmb = 0.08f * b;

    MeshPSUniforms u{};
    u.ambient = Vec4(gAmb + mAmb, gAmb + mAmb, gAmb * 1.04f + mAmb, lightingEnabled ? 1.0f : 0.0f);
    u.lightDir[0] = Vec4(SafeNormalize(Vec3(-0.55f, -1.0f, 0.35f)), 0.0f);
    u.lightDir[1] = Vec4(SafeNormalize(Vec3(0.45f, 0.70f, -0.55f)), 0.0f);
    u.lightDir[2] = Vec4(SafeNormalize(Vec3(-0.20f, -0.35f, -0.85f)), 0.0f);
    u.lightCol[0] = Vec4(0.38f * b, 0.38f * b, 0.37f * b, 0.0f);
    u.lightCol[1] = Vec4(0.30f * b, 0.31f * b, 0.33f * b, 0.0f);
    u.lightCol[2] = Vec4(0.14f * b, 0.14f * b, 0.15f * b, 0.0f);
    return u;
}

} // namespace Core3D

