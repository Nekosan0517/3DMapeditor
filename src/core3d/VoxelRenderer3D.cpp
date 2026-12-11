#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"
#include <algorithm>
#include <array>
#include <vector>

namespace Core3D {

namespace {

struct RenderResources {
    int fillLight1 = -1;
    int fillLight2 = -1;
    std::array<int, VoxelRenderer3D::kMaxDynamicPointLights> pointLights{ -1, -1, -1, -1, -1 };
    std::vector<ChunkLightSource> activeLightScratch;
    int wireframeTex = -1;
    DynamicMeshBatch scratchBatch;

    ~RenderResources() { Release(); }

    void EnsureFillLights() {
        if (fillLight1 == -1) {
            fillLight1 = CreateDirLightHandle(VNorm(VGet(0.6f, 0.5f, -0.5f)));
            if (fillLight1 != -1) {
                SetLightAmbColorHandle(fillLight1, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                SetLightSpcColorHandle(fillLight1, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }
        if (fillLight2 == -1) {
            fillLight2 = CreateDirLightHandle(VNorm(VGet(0.4f, -0.3f, -0.7f)));
            if (fillLight2 != -1) {
                SetLightAmbColorHandle(fillLight2, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                SetLightSpcColorHandle(fillLight2, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }
    }

    void ApplyFillLights(float brightness) const {
        if (fillLight1 != -1) {
            SetLightDifColorHandle(fillLight1, GetColorF(0.42f * brightness, 0.44f * brightness, 0.48f * brightness, 0.0f));
            SetLightEnableHandle(fillLight1, TRUE);
        }
        if (fillLight2 != -1) {
            SetLightDifColorHandle(fillLight2, GetColorF(0.28f * brightness, 0.28f * brightness, 0.30f * brightness, 0.0f));
            SetLightEnableHandle(fillLight2, TRUE);
        }
    }

    void EnsurePointLights() {
        for (int& handle : pointLights) {
            if (handle == -1) {
                handle = CreatePointLightHandle(VGet(0.0f, 0.0f, 0.0f), 10.0f, 0.25f, 0.2f, 0.05f);
                if (handle != -1) {
                    SetLightSpcColorHandle(handle, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
                    SetLightEnableHandle(handle, FALSE);
                }
            }
        }
    }

    void SetPointLightsDisabled() const {
        for (int handle : pointLights) {
            if (handle != -1) {
                SetLightEnableHandle(handle, FALSE);
            }
        }
    }

    size_t ApplyPointLights(const std::vector<ChunkLightSource>& lights) {
        if (lights.empty()) {
            SetPointLightsDisabled();
            return 0;
        }
        EnsurePointLights();
        size_t activeCount = 0;
        for (size_t i = 0; i < pointLights.size(); ++i) {
            const int handle = pointLights[i];
            if (handle == -1) {
                continue;
            }
            if (i < lights.size()) {
                const auto& src = lights[i];
                const float range = (std::max)(src.worldRange, 0.5f);
                const float r = (src.color.r / 255.0f) * src.intensity;
                const float g = (src.color.g / 255.0f) * src.intensity;
                const float b = (src.color.b / 255.0f) * src.intensity;
                SetLightPositionHandle(handle, src.worldPos);
                SetLightRangeAttenHandle(handle, range, 0.25f, 1.5f / range, 3.0f / (range * range));
                SetLightDifColorHandle(handle, GetColorF(r, g, b, 0.0f));
                SetLightAmbColorHandle(handle, GetColorF(r * 0.14f, g * 0.14f, b * 0.14f, 0.0f));
                SetLightEnableHandle(handle, TRUE);
                ++activeCount;
            }
            else {
                SetLightEnableHandle(handle, FALSE);
            }
        }
        return activeCount;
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
            for (int handle : pointLights) {
                if (handle != -1) {
                    DeleteLightHandle(handle);
                }
            }
        }
        wireframeTex = -1;
        fillLight1 = -1;
        fillLight2 = -1;
        pointLights.fill(-1);
        activeLightScratch.clear();
        activeLightScratch.shrink_to_fit();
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
    const float gAmb = 0.04f + 0.26f * b;

    // 全方向から視認できるよう環境光＋多方向ディレクショナルライトを設定
    SetGlobalAmbientLight(GetColorF(gAmb, gAmb, gAmb * 1.06f, 0.0f));

    SetLightEnable(TRUE);
    SetLightDirection(VNorm(VGet(-0.5f, -1.0f, 0.4f)));
    SetLightDifColor(GetColorF(0.70f * b, 0.70f * b, 0.68f * b, 0.0f));
    SetLightAmbColor(GetColorF(0.10f * b, 0.10f * b, 0.10f * b, 0.0f));

    auto& res = GetRenderResources();
    res.EnsureFillLights();
    res.ApplyFillLights(b);
    res.SetPointLightsDisabled();
}

void VoxelRenderer3D::End3DPass() {
    auto& res = GetRenderResources();
    res.SetPointLightsDisabled();
    res.SetFillLightsEnabled(false);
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

    auto& res = GetRenderResources();
    if (options.enablePointLights) {
        stats.totalLights = chunkCache.CollectNearestLights(
            options.lightFocusPos, kMaxDynamicPointLights, res.activeLightScratch);
        stats.activeLights = res.ApplyPointLights(res.activeLightScratch);
    }
    else {
        stats.totalLights = chunkCache.CollectNearestLights(options.lightFocusPos, 0, res.activeLightScratch);
        res.SetPointLightsDisabled();
    }

    const int solidGraph = options.showWireframe ? GetWireframeTextureHandle() : DX_NONE_GRAPH;
    ScopedDrawMode drawMode(DX_DRAWMODE_BILINEAR, solidGraph != DX_NONE_GRAPH);
    chunkCache.Draw(solidGraph, options.showOrientationIndicators, stats);
    res.SetPointLightsDisabled();
    return stats;
}

} // namespace Core3D
