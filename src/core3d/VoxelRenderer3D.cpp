#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"

namespace Core3D {

namespace {

int g_fillLightHandle1 = -1;
int g_fillLightHandle2 = -1;
int g_wireframeTexHandle = -1;

void EnsureFillLightsInitialized() {
    if (g_fillLightHandle1 == -1) {
        g_fillLightHandle1 = CreateDirLightHandle(VNorm(VGet(0.6f, 0.5f, -0.5f)));
        if (g_fillLightHandle1 != -1) {
            SetLightDifColorHandle(g_fillLightHandle1, GetColorF(0.42f, 0.44f, 0.48f, 0.0f));
            SetLightAmbColorHandle(g_fillLightHandle1, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
            SetLightSpcColorHandle(g_fillLightHandle1, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
        }
    }
    if (g_fillLightHandle2 == -1) {
        g_fillLightHandle2 = CreateDirLightHandle(VNorm(VGet(0.4f, -0.3f, -0.7f)));
        if (g_fillLightHandle2 != -1) {
            SetLightDifColorHandle(g_fillLightHandle2, GetColorF(0.28f, 0.28f, 0.30f, 0.0f));
            SetLightAmbColorHandle(g_fillLightHandle2, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
            SetLightSpcColorHandle(g_fillLightHandle2, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
        }
    }
}

} // namespace

int VoxelRenderer3D::GetWireframeTextureHandle() {
    if (g_wireframeTexHandle != -1) {
        return g_wireframeTexHandle;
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

    g_wireframeTexHandle = CreateGraphFromSoftImage(softImg);
    DeleteSoftImage(softImg);
    return (g_wireframeTexHandle != -1) ? g_wireframeTexHandle : DX_NONE_GRAPH;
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

    EnsureFillLightsInitialized();
    if (g_fillLightHandle1 != -1) {
        SetLightEnableHandle(g_fillLightHandle1, TRUE);
    }
    if (g_fillLightHandle2 != -1) {
        SetLightEnableHandle(g_fillLightHandle2, TRUE);
    }
}

void VoxelRenderer3D::End3DPass() {
    if (g_fillLightHandle1 != -1) {
        SetLightEnableHandle(g_fillLightHandle1, FALSE);
    }
    if (g_fillLightHandle2 != -1) {
        SetLightEnableHandle(g_fillLightHandle2, FALSE);
    }
    SetUseLighting(FALSE);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);
}

void VoxelRenderer3D::Shutdown() {
    if (g_wireframeTexHandle != -1) {
        DeleteGraph(g_wireframeTexHandle);
        g_wireframeTexHandle = -1;
    }
    if (g_fillLightHandle1 != -1) {
        DeleteLightHandle(g_fillLightHandle1);
        g_fillLightHandle1 = -1;
    }
    if (g_fillLightHandle2 != -1) {
        DeleteLightHandle(g_fillLightHandle2);
        g_fillLightHandle2 = -1;
    }
}

VoxelRenderStats VoxelRenderer3D::DrawVoxelMap(
    VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    VoxelChunkRenderCache& chunkCache,
    const VoxelRenderOptions& options) {

    VoxelRenderStats stats{};
    stats.rebuiltChunksThisFrame = chunkCache.Sync(map, registry, modelCache);

    const int solidGraph = options.showWireframe
        ? GetWireframeTextureHandle()
        : DX_NONE_GRAPH;

    const int prevDrawMode = GetDrawMode();
    if (solidGraph != DX_NONE_GRAPH) {
        SetDrawMode(DX_DRAWMODE_BILINEAR);
    }

    chunkCache.Draw(
        solidGraph,
        options.showOrientationIndicators,
        stats);

    if (solidGraph != DX_NONE_GRAPH) {
        SetDrawMode(prevDrawMode);
    }
    return stats;
}

} // namespace Core3D
