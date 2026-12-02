#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"

namespace Core3D {

namespace {

int g_fillLightHandle1 = -1;
int g_fillLightHandle2 = -1;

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

void DrawGridPlaneQuad(
    const VECTOR& p0,
    const VECTOR& p1,
    const VECTOR& p2,
    const VECTOR& p3,
    int r,
    int g,
    int b,
    int alpha) {

    const COLOR_U8 dif = GetColorU8(r, g, b, 255);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 0);
    const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);

    auto makeVert = [&](const VECTOR& pos) {
        VERTEX3D v{};
        v.pos = pos;
        v.norm = norm;
        v.dif = dif;
        v.spc = spc;
        return v;
    };

    VERTEX3D verts[6] = {
        makeVert(p0), makeVert(p1), makeVert(p2),
        makeVert(p0), makeVert(p2), makeVert(p3)
    };

    SetUseLighting(FALSE);
    SetUseBackCulling(FALSE);
    SetWriteZBuffer3D(FALSE);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
    DrawPolygon3D(verts, 2, DX_NONE_GRAPH, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    SetWriteZBuffer3D(TRUE);
    SetUseBackCulling(TRUE);
    SetUseLighting(TRUE);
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
    if (g_fillLightHandle1 != -1) {
        DeleteLightHandle(g_fillLightHandle1);
        g_fillLightHandle1 = -1;
    }
    if (g_fillLightHandle2 != -1) {
        DeleteLightHandle(g_fillLightHandle2);
        g_fillLightHandle2 = -1;
    }
}

void VoxelRenderer3D::DrawGrid(int activeLayerY, float voxelSize, const VoxelRenderOptions& options) {
    if (!options.showGrid) {
        return;
    }

    const int extent = options.gridHalfExtent;
    const float planeY = (static_cast<float>(activeLayerY) - 0.5f) * voxelSize;
    const float minEdge = (-static_cast<float>(extent) - 0.5f) * voxelSize;
    const float maxEdge = ( static_cast<float>(extent) + 0.5f) * voxelSize;

    DrawGridPlaneQuad(
        VGet(minEdge, planeY, minEdge),
        VGet(maxEdge, planeY, minEdge),
        VGet(maxEdge, planeY, maxEdge),
        VGet(minEdge, planeY, maxEdge),
        120, 125, 135, 48);

    const unsigned int minorColor = GetColor(65, 68, 75);
    const unsigned int majorColor = GetColor(105, 112, 125);

    for (int i = -extent; i <= extent + 1; ++i) {
        float offset = (static_cast<float>(i) - 0.5f) * voxelSize;
        unsigned int col = (i % 5 == 0) ? majorColor : minorColor;

        DrawLine3D(VGet(minEdge, planeY, offset), VGet(maxEdge, planeY, offset), col);
        DrawLine3D(VGet(offset, planeY, minEdge), VGet(offset, planeY, maxEdge), col);
    }

    // World origin axes (X=Red, Y=Green, Z=Blue)
    const float axisLen = voxelSize * 2.5f;
    const float originY = planeY + 0.01f;
    DrawLine3D(VGet(0.0f, originY, 0.0f), VGet(axisLen, originY, 0.0f), GetColor(235, 70, 70));
    DrawLine3D(VGet(0.0f, originY, 0.0f), VGet(0.0f, originY + axisLen, 0.0f), GetColor(70, 235, 95));
    DrawLine3D(VGet(0.0f, originY, 0.0f), VGet(0.0f, originY, axisLen), GetColor(75, 145, 250));
}

void VoxelRenderer3D::DrawFillOriginGrid(
    const VoxelCoord& origin,
    float voxelSize,
    const VoxelRenderOptions& options) {

    if (!options.showGrid) {
        return;
    }

    const int extent = options.gridHalfExtent;
    const float planeY = (static_cast<float>(origin.y) - 0.5f) * voxelSize;
    const float minX = (static_cast<float>(origin.x - extent) - 0.5f) * voxelSize;
    const float maxX = (static_cast<float>(origin.x + extent) + 0.5f) * voxelSize;
    const float minZ = (static_cast<float>(origin.z - extent) - 0.5f) * voxelSize;
    const float maxZ = (static_cast<float>(origin.z + extent) + 0.5f) * voxelSize;

    DrawGridPlaneQuad(
        VGet(minX, planeY, minZ),
        VGet(maxX, planeY, minZ),
        VGet(maxX, planeY, maxZ),
        VGet(minX, planeY, maxZ),
        95, 130, 145, 52);

    const unsigned int minorColor = GetColor(55, 92, 108);
    const unsigned int majorColor = GetColor(90, 170, 200);

    for (int i = -extent; i <= extent + 1; ++i) {
        const unsigned int col = (i % 5 == 0) ? majorColor : minorColor;
        const float xPos = (static_cast<float>(origin.x + i) - 0.5f) * voxelSize;
        const float zPos = (static_cast<float>(origin.z + i) - 0.5f) * voxelSize;

        DrawLine3D(VGet(minX, planeY, zPos), VGet(maxX, planeY, zPos), col);
        DrawLine3D(VGet(xPos, planeY, minZ), VGet(xPos, planeY, maxZ), col);
    }

    // Origin axes centered at Fill Corner A
    const float ox = static_cast<float>(origin.x) * voxelSize;
    const float oz = static_cast<float>(origin.z) * voxelSize;
    const float oy = planeY + 0.015f;
    const float axisLen = voxelSize * 2.5f;
    DrawLine3D(VGet(ox, oy, oz), VGet(ox + axisLen, oy, oz), GetColor(245, 85, 85));
    DrawLine3D(VGet(ox, oy, oz), VGet(ox, oy + axisLen, oz), GetColor(85, 245, 110));
    DrawLine3D(VGet(ox, oy, oz), VGet(ox, oy, oz + axisLen), GetColor(90, 165, 255));
}

void VoxelRenderer3D::DrawFillVerticalGrid(
    const VoxelCoord& origin,
    const VoxelCoord& planeEnd,
    int currentY,
    bool useXYPlane,
    float voxelSize,
    const VoxelRenderOptions& options) {

    if (!options.showGrid) {
        return;
    }

    const int hExtent = (options.gridHalfExtent < 8) ? options.gridHalfExtent : 8;
    const int vExtent = options.gridHalfExtent;

    const float minY = (static_cast<float>(origin.y - vExtent) - 0.5f) * voxelSize;
    const float maxY = (static_cast<float>(origin.y + vExtent) + 0.5f) * voxelSize;
    const float baseLineY = (static_cast<float>(origin.y) - 0.5f) * voxelSize;
    const float activeSideY = (currentY >= origin.y) ? 0.5f : -0.5f;
    const float activeLineY = (static_cast<float>(currentY) + activeSideY) * voxelSize;

    const unsigned int minorColor = GetColor(55, 108, 95);
    const unsigned int majorColor = GetColor(92, 192, 165);
    const unsigned int baseYColor = GetColor(255, 215, 80);
    const unsigned int activeYColor = GetColor(90, 245, 255);
    const unsigned int axisYColor = GetColor(95, 255, 130);

    if (useXYPlane) {
        // Place plane on the outer Z face of the origin block so it never penetrates the fill region.
        const float sideZ = (planeEnd.z >= origin.z) ? -0.51f : 0.51f;
        const float planeZ = (static_cast<float>(origin.z) + sideZ) * voxelSize;
        const float minX = (static_cast<float>(origin.x - hExtent) - 0.5f) * voxelSize;
        const float maxX = (static_cast<float>(origin.x + hExtent) + 0.5f) * voxelSize;

        DrawGridPlaneQuad(
            VGet(minX, minY, planeZ),
            VGet(maxX, minY, planeZ),
            VGet(maxX, maxY, planeZ),
            VGet(minX, maxY, planeZ),
            95, 140, 130, 56);

        for (int i = -hExtent; i <= hExtent + 1; ++i) {
            const unsigned int col = (i % 5 == 0) ? majorColor : minorColor;
            const float xPos = (static_cast<float>(origin.x + i) - 0.5f) * voxelSize;
            DrawLine3D(VGet(xPos, minY, planeZ), VGet(xPos, maxY, planeZ), col);
        }
        for (int j = -vExtent; j <= vExtent + 1; ++j) {
            const unsigned int col = (j % 5 == 0) ? majorColor : minorColor;
            const float yPos = (static_cast<float>(origin.y + j) - 0.5f) * voxelSize;
            DrawLine3D(VGet(minX, yPos, planeZ), VGet(maxX, yPos, planeZ), col);
        }

        const float sideX = (planeEnd.x >= origin.x) ? -0.5f : 0.5f;
        const float originEdgeX = (static_cast<float>(origin.x) + sideX) * voxelSize;
        DrawLine3D(VGet(originEdgeX, minY, planeZ), VGet(originEdgeX, maxY, planeZ), axisYColor);
        DrawLine3D(VGet(minX, baseLineY, planeZ), VGet(maxX, baseLineY, planeZ), baseYColor);
        DrawLine3D(VGet(minX, activeLineY, planeZ), VGet(maxX, activeLineY, planeZ), activeYColor);
    }
    else {
        // Place plane on the outer X face of the origin block so it never penetrates the fill region.
        const float sideX = (planeEnd.x >= origin.x) ? -0.51f : 0.51f;
        const float planeX = (static_cast<float>(origin.x) + sideX) * voxelSize;
        const float minZ = (static_cast<float>(origin.z - hExtent) - 0.5f) * voxelSize;
        const float maxZ = (static_cast<float>(origin.z + hExtent) + 0.5f) * voxelSize;

        DrawGridPlaneQuad(
            VGet(planeX, minY, minZ),
            VGet(planeX, minY, maxZ),
            VGet(planeX, maxY, maxZ),
            VGet(planeX, maxY, minZ),
            95, 140, 130, 56);

        for (int i = -hExtent; i <= hExtent + 1; ++i) {
            const unsigned int col = (i % 5 == 0) ? majorColor : minorColor;
            const float zPos = (static_cast<float>(origin.z + i) - 0.5f) * voxelSize;
            DrawLine3D(VGet(planeX, minY, zPos), VGet(planeX, maxY, zPos), col);
        }
        for (int j = -vExtent; j <= vExtent + 1; ++j) {
            const unsigned int col = (j % 5 == 0) ? majorColor : minorColor;
            const float yPos = (static_cast<float>(origin.y + j) - 0.5f) * voxelSize;
            DrawLine3D(VGet(planeX, yPos, minZ), VGet(planeX, yPos, maxZ), col);
        }

        const float sideZ = (planeEnd.z >= origin.z) ? -0.5f : 0.5f;
        const float originEdgeZ = (static_cast<float>(origin.z) + sideZ) * voxelSize;
        DrawLine3D(VGet(planeX, minY, originEdgeZ), VGet(planeX, maxY, originEdgeZ), axisYColor);
        DrawLine3D(VGet(planeX, baseLineY, minZ), VGet(planeX, baseLineY, maxZ), baseYColor);
        DrawLine3D(VGet(planeX, activeLineY, minZ), VGet(planeX, activeLineY, maxZ), activeYColor);
    }
}

void VoxelRenderer3D::DrawVoxelMap(
    const VoxelMap& map,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    const VoxelRenderOptions& options) {

    const float s = map.GetVoxelSize();
    const float half = s * 0.5f;
    const unsigned int wireColor = GetColor(25, 25, 30);
    const unsigned int specColor = GetColor(40, 40, 40);

    for (const auto& block : map.GetAllBlocks()) {
        const BlockDefinition* def = registry.Find(block.blockId);

        std::string modelPath = !block.modelPath.empty()
            ? block.modelPath
            : (def ? def->defaultModelPath : std::string{});

        std::shared_ptr<const ModelData3D> model = modelPath.empty()
            ? nullptr
            : modelCache.GetOrLoad(modelPath);

        if (model) {
            MATRIX world = GetVoxelWorldMatrix(block.coord, s, block.facing, block.quarterTurn);
            ModelLoader::DrawTransformed(*model, world);
        }
        else {
            ColorRGB rgb = def ? def->color : ColorRGB{ 180, 180, 180 };
            VECTOR pos1 = VGet(
                static_cast<float>(block.coord.x) * s - half,
                static_cast<float>(block.coord.y) * s - half,
                static_cast<float>(block.coord.z) * s - half);
            VECTOR pos2 = VGet(
                static_cast<float>(block.coord.x) * s + half,
                static_cast<float>(block.coord.y) * s + half,
                static_cast<float>(block.coord.z) * s + half);

            DrawCube3D(pos1, pos2, GetColor(rgb.r, rgb.g, rgb.b), specColor, TRUE);
            if (options.showWireframe) {
                DrawCube3D(pos1, pos2, wireColor, wireColor, FALSE);
            }
        }

        if (options.showOrientationIndicators && block.hasOrientation) {
            DrawOrientationIndicator(
                block.coord,
                block.facing,
                block.quarterTurn,
                s,
                GetColor(255, 230, 80));
        }
    }
}

void VoxelRenderer3D::DrawHoverPreview(
    const VoxelCoord& coord,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    bool hasOrientation,
    float voxelSize,
    HoverPreviewMode mode) {

    const float half = voxelSize * 0.51f;
    VECTOR pos1 = VGet(
        static_cast<float>(coord.x) * voxelSize - half,
        static_cast<float>(coord.y) * voxelSize - half,
        static_cast<float>(coord.z) * voxelSize - half);
    VECTOR pos2 = VGet(
        static_cast<float>(coord.x) * voxelSize + half,
        static_cast<float>(coord.y) * voxelSize + half,
        static_cast<float>(coord.z) * voxelSize + half);

    unsigned int color = GetColor(80, 235, 255);
    switch (mode) {
        case HoverPreviewMode::Delete: color = GetColor(255, 75, 75);  break;
        case HoverPreviewMode::Select: color = GetColor(255, 165, 40); break;
        case HoverPreviewMode::Normal:
        default:                       color = GetColor(80, 235, 255); break;
    }
    DrawCube3D(pos1, pos2, color, color, FALSE);

    if (mode == HoverPreviewMode::Normal && hasOrientation) {
        DrawOrientationIndicator(coord, facing, quarterTurn, voxelSize, GetColor(80, 255, 160));
    }
}

void VoxelRenderer3D::DrawSelectedHighlight(const VoxelCoord& coord, float voxelSize) {
    const float half = voxelSize * 0.53f;
    VECTOR pos1 = VGet(
        static_cast<float>(coord.x) * voxelSize - half,
        static_cast<float>(coord.y) * voxelSize - half,
        static_cast<float>(coord.z) * voxelSize - half);
    VECTOR pos2 = VGet(
        static_cast<float>(coord.x) * voxelSize + half,
        static_cast<float>(coord.y) * voxelSize + half,
        static_cast<float>(coord.z) * voxelSize + half);

    unsigned int selColor = GetColor(255, 185, 45);
    DrawCube3D(pos1, pos2, selColor, selColor, FALSE);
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

    const float half = voxelSize * 0.54f;
    VECTOR pos1 = VGet(
        static_cast<float>(bounds.min.x) * voxelSize - half,
        static_cast<float>(bounds.min.y) * voxelSize - half,
        static_cast<float>(bounds.min.z) * voxelSize - half);
    VECTOR pos2 = VGet(
        static_cast<float>(bounds.max.x) * voxelSize + half,
        static_cast<float>(bounds.max.y) * voxelSize + half,
        static_cast<float>(bounds.max.z) * voxelSize + half);

    if (drawFillOverlay) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 55);
        DrawCube3D(pos1, pos2, edgeColor, edgeColor, TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
    DrawCube3D(pos1, pos2, edgeColor, edgeColor, FALSE);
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
        const BlockDefinition* def = registry.Find(block.blockId);
        ColorRGB rgb = def ? def->color : ColorRGB{ 160, 220, 255 };

        VECTOR pos1 = VGet(
            static_cast<float>(block.coord.x) * voxelSize - half,
            static_cast<float>(block.coord.y) * voxelSize - half,
            static_cast<float>(block.coord.z) * voxelSize - half);
        VECTOR pos2 = VGet(
            static_cast<float>(block.coord.x) * voxelSize + half,
            static_cast<float>(block.coord.y) * voxelSize + half,
            static_cast<float>(block.coord.z) * voxelSize + half);

        DrawCube3D(pos1, pos2, GetColor(rgb.r, rgb.g, rgb.b), specColor, TRUE);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    for (size_t i = 0; i < blocks.size(); i += step) {
        const auto& block = blocks[i];
        VECTOR pos1 = VGet(
            static_cast<float>(block.coord.x) * voxelSize - half,
            static_cast<float>(block.coord.y) * voxelSize - half,
            static_cast<float>(block.coord.z) * voxelSize - half);
        VECTOR pos2 = VGet(
            static_cast<float>(block.coord.x) * voxelSize + half,
            static_cast<float>(block.coord.y) * voxelSize + half,
            static_cast<float>(block.coord.z) * voxelSize + half);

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
