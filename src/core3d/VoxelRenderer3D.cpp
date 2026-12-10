#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"

namespace Core3D {

namespace {

struct RenderResources {
    int fillLight1 = -1;
    int fillLight2 = -1;
    int wireframeTex = -1;
    DynamicMeshBatch scratchBatch;

    ~RenderResources() { Release(); }

    void EnsureFillLights() {
        if (fillLight1 == -1) {
            fillLight1 = CreateDirLightHandle(VNorm(VGet(0.6f, 0.5f, -0.5f)));
            if (fillLight1 != -1) {
                SetLightDifColorHandle(fillLight1, GetColorF(0.42f, 0.44f, 0.48f, 0.0f));
                SetLightAmbColorHandle(fillLight1, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                SetLightSpcColorHandle(fillLight1, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }
        if (fillLight2 == -1) {
            fillLight2 = CreateDirLightHandle(VNorm(VGet(0.4f, -0.3f, -0.7f)));
            if (fillLight2 != -1) {
                SetLightDifColorHandle(fillLight2, GetColorF(0.28f, 0.28f, 0.30f, 0.0f));
                SetLightAmbColorHandle(fillLight2, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                SetLightSpcColorHandle(fillLight2, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }
    }

    void SetFillLightsEnabled(bool enabled) const {
        const int flag = enabled ? TRUE : FALSE;
        if (fillLight1 != -1) {
            SetLightEnableHandle(fillLight1, flag);
        }
        if (fillLight2 != -1) {
            SetLightEnableHandle(fillLight2, flag);
        }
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
            if (wireframeTex != -1) {
                DeleteGraph(wireframeTex);
            }
            if (fillLight1 != -1) {
                DeleteLightHandle(fillLight1);
            }
            if (fillLight2 != -1) {
                DeleteLightHandle(fillLight2);
            }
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

void VoxelRenderer3D::Begin3DPass() {
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);

    // 全方向から視認できるよう環境光＋多方向ディレクショナルライトを設定
    SetGlobalAmbientLight(GetColorF(0.30f, 0.30f, 0.32f, 0.0f));

    SetLightEnable(TRUE);
    SetLightDirection(VNorm(VGet(-0.5f, -1.0f, 0.4f)));
    SetLightDifColor(GetColorF(0.70f, 0.70f, 0.68f, 0.0f));
    SetLightAmbColor(GetColorF(0.10f, 0.10f, 0.10f, 0.0f));

    auto& res = GetRenderResources();
    res.EnsureFillLights();
    res.SetFillLightsEnabled(true);
}

void VoxelRenderer3D::End3DPass() {
    GetRenderResources().SetFillLightsEnabled(false);
    SetUseLighting(FALSE);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);
}

void VoxelRenderer3D::Shutdown() {
    GetRenderResources().Release();
}

VoxelRenderStats VoxelRenderer3D::DrawVoxelMap(
    VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    VoxelChunkRenderCache& chunkCache,
    const VoxelMapRenderOptions& options) {

    VoxelRenderStats stats{};
    chunkCache.Sync(map, registry, modelCache);

    const int solidGraph = options.showWireframe ? GetWireframeTextureHandle() : DX_NONE_GRAPH;
    ScopedDrawMode drawMode(DX_DRAWMODE_BILINEAR, solidGraph != DX_NONE_GRAPH);
    chunkCache.Draw(solidGraph, options.showOrientationIndicators, stats);
    return stats;
}

} // namespace Core3D
