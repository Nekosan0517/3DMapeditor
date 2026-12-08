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

int EnsureWireframeTextureInitialized() {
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
        ? EnsureWireframeTextureInitialized()
        : DX_NONE_GRAPH;

    const int prevDrawMode = GetDrawMode();
    if (solidGraph != DX_NONE_GRAPH) {
        SetDrawMode(DX_DRAWMODE_BILINEAR);
    }

    chunkCache.Draw(
        solidGraph,
        map.GetVoxelSize(),
        options.showOrientationIndicators,
        stats);

    if (solidGraph != DX_NONE_GRAPH) {
        SetDrawMode(prevDrawMode);
    }
    return stats;
}

void VoxelRenderer3D::DrawHoverPreview(
    const VoxelCoord& coord,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    bool hasOrientation,
    float voxelSize,
    HoverPreviewMode mode) {

    VECTOR pos1{}, pos2{};
    MakeVoxelWorldAABB(coord, voxelSize, voxelSize * 0.51f, pos1, pos2);

    unsigned int color = GetColor(80, 235, 255);
    switch (mode) {
        case HoverPreviewMode::Delete: color = GetColor(255, 75, 75);  break;
        case HoverPreviewMode::Select: color = GetColor(255, 165, 40); break;
        case HoverPreviewMode::Normal:
        default:                       color = GetColor(80, 235, 255); break;
    }
    SetUseLighting(FALSE);
    DrawCube3D(pos1, pos2, color, color, FALSE);

    if (mode == HoverPreviewMode::Normal && hasOrientation) {
        DrawOrientationIndicator(coord, facing, quarterTurn, voxelSize, GetColor(80, 255, 160));
    }
    SetUseLighting(TRUE);
}

void VoxelRenderer3D::DrawSelectedHighlight(const VoxelCoord& coord, float voxelSize) {
    VECTOR pos1{}, pos2{};
    MakeVoxelWorldAABB(coord, voxelSize, voxelSize * 0.53f, pos1, pos2);

    unsigned int selColor = GetColor(255, 165, 35);
    SetUseLighting(FALSE);
    DrawCube3D(pos1, pos2, selColor, selColor, FALSE);
    SetUseLighting(TRUE);
}

void VoxelRenderer3D::DrawSelectedBlocks(const std::vector<VoxelCoord>& coords, float voxelSize) {
    for (const auto& coord : coords) {
        DrawSelectedHighlight(coord, voxelSize);
    }
}

void VoxelRenderer3D::DrawBoundsBox(
    const VoxelBounds& bounds,
    float voxelSize,
    unsigned int edgeColor,
    bool drawFillOverlay) {

    const float half = voxelSize * 0.545f;
    VECTOR pos1 = VGet(
        static_cast<float>(bounds.min.x) * voxelSize - half,
        static_cast<float>(bounds.min.y) * voxelSize - half,
        static_cast<float>(bounds.min.z) * voxelSize - half);
    VECTOR pos2 = VGet(
        static_cast<float>(bounds.max.x) * voxelSize + half,
        static_cast<float>(bounds.max.y) * voxelSize + half,
        static_cast<float>(bounds.max.z) * voxelSize + half);

    SetUseLighting(FALSE);
    if (drawFillOverlay) {
        // Keep Z-write off for translucent overlays so interior cursors and far edges stay visible.
        SetWriteZBuffer3D(FALSE);
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 55);
        DrawCube3D(pos1, pos2, edgeColor, GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        SetWriteZBuffer3D(TRUE);
    }
    DrawCube3D(pos1, pos2, edgeColor, edgeColor, FALSE);
    SetUseLighting(TRUE);
}

void VoxelRenderer3D::DrawGhostBlocks(
    const std::vector<VoxelBlock>& blocks,
    const BlockRegistry& registry,
    float voxelSize,
    bool isPastePreview) {

    if (blocks.empty()) {
        return;
    }

    // Cap per-voxel ghost drawing to keep frame rate responsive on massive fill previews.
    constexpr size_t MAX_DETAILED_GHOSTS = 1500;
    const size_t step = (blocks.size() > MAX_DETAILED_GHOSTS)
        ? (blocks.size() / MAX_DETAILED_GHOSTS) + 1
        : 1;

    const float half = voxelSize * 0.49f;
    const unsigned int wireColor = isPastePreview
        ? GetColor(95, 255, 165)
        : GetColor(90, 210, 255);
    const unsigned int specColor = GetColor(30, 30, 30);

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 115);
    for (size_t i = 0; i < blocks.size(); i += step) {
        const auto& block = blocks[i];
        ColorRGB rgb{ 160, 220, 255 };
        if (block.useCustomColor) {
            rgb = block.customColor;
        }
        else if (const BlockDefinition* def = registry.Find(block.blockId)) {
            rgb = def->color;
        }

        VECTOR pos1{}, pos2{};
        MakeVoxelWorldAABB(block.coord, voxelSize, half, pos1, pos2);
        DrawCube3D(pos1, pos2, GetColor(rgb.r, rgb.g, rgb.b), specColor, TRUE);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    SetUseLighting(FALSE);
    for (size_t i = 0; i < blocks.size(); i += step) {
        const auto& block = blocks[i];
        VECTOR pos1{}, pos2{};
        MakeVoxelWorldAABB(block.coord, voxelSize, half, pos1, pos2);
        DrawCube3D(pos1, pos2, wireColor, wireColor, FALSE);

        if (isPastePreview && block.hasOrientation) {
            DrawOrientationIndicator(
                block.coord,
                block.facing,
                block.quarterTurn,
                voxelSize,
                GetColor(110, 255, 175));
        }
    }
    SetUseLighting(TRUE);
}

void VoxelRenderer3D::DrawOrientationIndicator(
    const VoxelCoord& coord,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    float voxelSize,
    unsigned int arrowColor) {

    MATRIX world = GetVoxelWorldMatrix(coord, voxelSize, facing, quarterTurn);

    // Local forward is +Z, local up is +Y, local right is +X.
    const float stemLen = voxelSize * 0.72f;
    const float headBase = voxelSize * 0.50f;
    const float headHalfW = voxelSize * 0.16f;
    const float upMarkerLen = voxelSize * 0.32f;

    VECTOR center = VTransform(VGet(0.0f, 0.0f, 0.0f), world);
    VECTOR tip    = VTransform(VGet(0.0f, 0.0f, stemLen), world);
    VECTOR headL  = VTransform(VGet(-headHalfW, 0.0f, headBase), world);
    VECTOR headR  = VTransform(VGet( headHalfW, 0.0f, headBase), world);
    VECTOR upTip  = VTransform(VGet(0.0f, upMarkerLen, headBase * 0.5f), world);
    VECTOR upBase = VTransform(VGet(0.0f, 0.0f, headBase * 0.5f), world);

    // Draw facing arrow and local-up tick to make both facing and 90-degree quarterTurn obvious.
    DrawLine3D(center, tip, arrowColor);
    DrawLine3D(tip, headL, arrowColor);
    DrawLine3D(tip, headR, arrowColor);
    DrawLine3D(upBase, upTip, GetColor(255, 140, 255));
}

} // namespace Core3D
