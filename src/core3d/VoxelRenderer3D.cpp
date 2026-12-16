#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"
#include <algorithm>

namespace Core3D {

namespace {

struct RenderResources {
    int fillLight1 = -1;
    int fillLight2 = -1;
    int wireframeTex = -1;
    DynamicMeshBatch scratchBatch;

    ~RenderResources() { Release(); }

    void EnsureDirLight(int& handle, const VECTOR& direction) {
        if (handle == -1) {
            handle = CreateDirLightHandle(VNorm(direction));
            if (handle != -1) {
                SetLightAmbColorHandle(handle, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                SetLightSpcColorHandle(handle, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                SetLightEnableHandle(handle, FALSE);
            }
        }
    }

    void ApplyFillLights(float b) {
        // Multi-directional fill lights prevent unlit faces (-X, -Y, +Z) from collapsing into flat shadow.
        EnsureDirLight(fillLight1, VGet(0.45f, 0.70f, -0.55f));
        EnsureDirLight(fillLight2, VGet(-0.20f, -0.35f, -0.85f));
        if (fillLight1 != -1) {
            SetLightDifColorHandle(fillLight1, GetColorF(0.30f * b, 0.31f * b, 0.33f * b, 0.0f));
            SetLightEnableHandle(fillLight1, TRUE);
        }
        if (fillLight2 != -1) {
            SetLightDifColorHandle(fillLight2, GetColorF(0.14f * b, 0.14f * b, 0.15f * b, 0.0f));
            SetLightEnableHandle(fillLight2, TRUE);
        }
    }

    void DisableFillLights() const {
        if (fillLight1 != -1) SetLightEnableHandle(fillLight1, FALSE);
        if (fillLight2 != -1) SetLightEnableHandle(fillLight2, FALSE);
    }

    int GetWireframeTexture() {
        if (wireframeTex != -1) {
            return wireframeTex;
        }

        constexpr int kTexSize = 128;
        constexpr int kBorderPx = 3;
        const int softImg = MakeARGB8ColorSoftImage(kTexSize, kTexSize);
        if (softImg == -1) {
            return DX_NONE_GRAPH;
        }

        for (int y = 0; y < kTexSize; ++y) {
            const int dy = (y < kTexSize - 1 - y) ? y : (kTexSize - 1 - y);
            for (int x = 0; x < kTexSize; ++x) {
                const int dx = (x < kTexSize - 1 - x) ? x : (kTexSize - 1 - x);
                const int edgeDist = (dx < dy) ? dx : dy;
                if (edgeDist < kBorderPx) {
                    DrawPixelSoftImage(softImg, x, y, 42, 42, 48, 255);
                }
                else if (edgeDist == kBorderPx) {
                    DrawPixelSoftImage(softImg, x, y, 145, 145, 152, 255);
                }
                else {
                    DrawPixelSoftImage(softImg, x, y, 255, 255, 255, 255);
                }
            }
        }

        wireframeTex = CreateGraphFromSoftImage(softImg);
        DeleteSoftImage(softImg);
        return (wireframeTex != -1) ? wireframeTex : DX_NONE_GRAPH;
    }

    void Release() {
        if (DxLib_IsInit() == TRUE) {
            if (wireframeTex != -1) DeleteGraph(wireframeTex);
            if (fillLight1 != -1) DeleteLightHandle(fillLight1);
            if (fillLight2 != -1) DeleteLightHandle(fillLight2);
        }
        wireframeTex = -1;
        fillLight1 = -1;
        fillLight2 = -1;
        scratchBatch.ReleaseMemory();
    }
};

RenderResources& GetRenderResources() {
    static RenderResources s_resources;
    return s_resources;
}

} // namespace

DynamicMeshBatch& VoxelRenderer3D::GetScratchBatch() {
    return GetRenderResources().scratchBatch;
}

int VoxelRenderer3D::GetWireframeTextureHandle() {
    return GetRenderResources().GetWireframeTexture();
}

void VoxelRenderer3D::Begin3DPass(float ambientBrightness) {
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);

    const float b = std::clamp(ambientBrightness, 0.05f, 1.0f);
    const float gAmb = 0.06f + 0.52f * b;
    SetGlobalAmbientLight(GetColorF(gAmb, gAmb, gAmb * 1.04f, 0.0f));

    SetLightEnable(TRUE);
    SetLightDirection(VNorm(VGet(-0.55f, -1.0f, 0.35f)));
    SetLightDifColor(GetColorF(0.38f * b, 0.38f * b, 0.37f * b, 0.0f));
    SetLightAmbColor(GetColorF(0.08f * b, 0.08f * b, 0.08f * b, 0.0f));
    SetLightSpcColor(GetColorF(0.0f, 0.0f, 0.0f, 0.0f));

    GetRenderResources().ApplyFillLights(b);
}

void VoxelRenderer3D::End3DPass() {
    GetRenderResources().DisableFillLights();
    SetUseLighting(FALSE);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);
}

void VoxelRenderer3D::Shutdown() {
    GetRenderResources().Release();
}

VoxelRenderStats VoxelRenderer3D::DrawVoxelMap(
    const Camera3D& camera,
    VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    VoxelChunkRenderCache& chunkCache,
    const VoxelMapRenderOptions& options) {

    VoxelRenderStats stats{};
    const LightingDisplayMode effectiveMode = options.forceAllEmissive
        ? LightingDisplayMode::EmissiveOnly
        : options.lightingMode;
    chunkCache.Sync(map, registry, modelCache, effectiveMode, options.ambientBrightness);

    const int solidGraph = options.showWireframe ? GetWireframeTextureHandle() : DX_NONE_GRAPH;
    ScopedDrawMode drawMode(DX_DRAWMODE_BILINEAR, solidGraph != DX_NONE_GRAPH);
    chunkCache.Draw(camera, solidGraph, options.showOrientationIndicators, effectiveMode, stats, options.forceAllEmissive);
    return stats;
}

} // namespace Core3D
