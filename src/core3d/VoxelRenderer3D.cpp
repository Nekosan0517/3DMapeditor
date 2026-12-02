#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"

namespace Core3D {

void VoxelRenderer3D::Begin3DPass() {
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
    SetLightDirection(VNorm(VGet(-0.5f, -1.0f, 0.4f)));
}

void VoxelRenderer3D::End3DPass() {
    SetUseLighting(FALSE);
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);
}

void VoxelRenderer3D::DrawGrid(int activeLayerY, float voxelSize, const VoxelRenderOptions& options) {
    if (!options.showGrid) {
        return;
    }

    const int extent = options.gridHalfExtent;
    const float planeY = (static_cast<float>(activeLayerY) - 0.5f) * voxelSize;
    const float minEdge = (-static_cast<float>(extent) - 0.5f) * voxelSize;
    const float maxEdge = ( static_cast<float>(extent) + 0.5f) * voxelSize;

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
