#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"
#include <array>

namespace Core3D {

namespace {

constexpr size_t kBatchMaxVertices = 60000;

struct BatchFaceSpec {
    int dx, dy, dz;
    VECTOR normal;
    std::array<std::array<int, 3>, 4> corners;
};

const std::array<BatchFaceSpec, 6>& GetBatchFaceSpecs() {
    static const std::array<BatchFaceSpec, 6> kFaces = {{
        { 0, 0, -1, VGet(0.0f, 0.0f, -1.0f), {{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }} },
        { 0, 0,  1, VGet(0.0f, 0.0f,  1.0f), {{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} }} },
        { -1, 0, 0, VGet(-1.0f, 0.0f, 0.0f), {{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} }} },
        {  1, 0, 0, VGet( 1.0f, 0.0f, 0.0f), {{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} }} },
        { 0,  1, 0, VGet(0.0f,  1.0f, 0.0f), {{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} }} },
        { 0, -1, 0, VGet(0.0f, -1.0f, 0.0f), {{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} }} },
    }};
    return kFaces;
}

void FlushDynamicPolygons(
    std::vector<VERTEX3D>& verts,
    std::vector<unsigned short>& indices,
    int graphHandle,
    int transFlag) {
    if (!verts.empty() && indices.size() >= 3) {
        DrawPolygonIndexed3D(
            verts.data(),
            static_cast<int>(verts.size()),
            indices.data(),
            static_cast<int>(indices.size() / 3),
            graphHandle,
            transFlag);
    }
    verts.clear();
    indices.clear();
}

void AppendDynamicFace(
    std::vector<VERTEX3D>& verts,
    std::vector<unsigned short>& indices,
    const float xs[2],
    const float ys[2],
    const float zs[2],
    const BatchFaceSpec& face,
    const COLOR_U8& dif,
    const COLOR_U8& spc,
    int graphHandle,
    int transFlag) {

    static constexpr float kU[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    static constexpr float kV[4] = { 1.0f, 0.0f, 0.0f, 1.0f };

    if (verts.size() + 4 > kBatchMaxVertices) {
        FlushDynamicPolygons(verts, indices, graphHandle, transFlag);
    }
    const unsigned short base = static_cast<unsigned short>(verts.size());
    for (size_t c = 0; c < 4; ++c) {
        VERTEX3D v{};
        v.pos = VGet(xs[face.corners[c][0]], ys[face.corners[c][1]], zs[face.corners[c][2]]);
        v.norm = face.normal;
        v.dif = dif;
        v.spc = spc;
        v.u = kU[c];
        v.v = kV[c];
        verts.push_back(v);
    }
    indices.push_back(base + 0);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
    indices.push_back(base + 0);
    indices.push_back(base + 2);
    indices.push_back(base + 3);
}

} // namespace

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

    const unsigned int selColor = GetColor(255, 165, 35);
    SetUseLighting(FALSE);
    DrawCube3D(pos1, pos2, selColor, selColor, FALSE);
    SetUseLighting(TRUE);
}

void VoxelRenderer3D::DrawSelectedBlocks(
    const std::unordered_set<VoxelCoord, VoxelCoordHash>& coords,
    float voxelSize) {

    if (coords.empty()) {
        return;
    }

    if (coords.size() <= 64) {
        const float half = voxelSize * 0.53f;
        const unsigned int selColor = GetColor(255, 165, 35);
        SetUseLighting(FALSE);
        for (const auto& coord : coords) {
            VECTOR pos1{}, pos2{};
            MakeVoxelWorldAABB(coord, voxelSize, half, pos1, pos2);
            DrawCube3D(pos1, pos2, selColor, selColor, FALSE);
        }
        SetUseLighting(TRUE);
        return;
    }

    static std::vector<VERTEX3D> verts;
    static std::vector<unsigned short> indices;
    verts.clear();
    indices.clear();

    const int wireTex = GetWireframeTextureHandle();
    const float half = voxelSize * 0.52f;
    const COLOR_U8 dif = GetColorU8(255, 175, 45, 255);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 255);
    const auto& faces = GetBatchFaceSpecs();

    SetUseLighting(FALSE);
    SetWriteZBuffer3D(FALSE);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 110);
    for (const auto& coord : coords) {
        const float cx = static_cast<float>(coord.x) * voxelSize;
        const float cy = static_cast<float>(coord.y) * voxelSize;
        const float cz = static_cast<float>(coord.z) * voxelSize;
        const float xs[2] = { cx - half, cx + half };
        const float ys[2] = { cy - half, cy + half };
        const float zs[2] = { cz - half, cz + half };
        for (const auto& face : faces) {
            const VoxelCoord nb{ coord.x + face.dx, coord.y + face.dy, coord.z + face.dz };
            if (coords.find(nb) != coords.end()) {
                continue;
            }
            AppendDynamicFace(verts, indices, xs, ys, zs, face, dif, spc, wireTex, TRUE);
        }
    }
    FlushDynamicPolygons(verts, indices, wireTex, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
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
    bool isPastePreview,
    const VoxelCoord& coordOffset) {

    if (blocks.empty()) {
        return;
    }

    constexpr size_t kMaxDetailedGhosts = 4096;
    const size_t step = (blocks.size() > kMaxDetailedGhosts)
        ? (blocks.size() / kMaxDetailedGhosts) + 1
        : 1;

    static std::vector<VERTEX3D> verts;
    static std::vector<unsigned short> indices;
    verts.clear();
    indices.clear();

    const bool hasOffset = !coordOffset.IsZero();
    if (hasOffset) {
        MATRIX offsetMat = MGetTranslate(VGet(
            static_cast<float>(coordOffset.x) * voxelSize,
            static_cast<float>(coordOffset.y) * voxelSize,
            static_cast<float>(coordOffset.z) * voxelSize));
        SetTransformToWorld(&offsetMat);
    }

    const int wireTex = GetWireframeTextureHandle();
    const float half = voxelSize * 0.495f;
    const COLOR_U8 spc = GetColorU8(30, 30, 30, 255);
    const auto& faces = GetBatchFaceSpecs();

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 125);
    for (size_t i = 0; i < blocks.size(); i += step) {
        const auto& block = blocks[i];
        ColorRGB rgb{ 160, 220, 255 };
        if (block.useCustomColor) {
            rgb = block.customColor;
        }
        else if (const BlockDefinition* def = registry.Find(block.blockId)) {
            rgb = def->color;
        }

        const COLOR_U8 dif = GetColorU8(rgb.r, rgb.g, rgb.b, 255);
        const float cx = static_cast<float>(block.coord.x) * voxelSize;
        const float cy = static_cast<float>(block.coord.y) * voxelSize;
        const float cz = static_cast<float>(block.coord.z) * voxelSize;
        const float xs[2] = { cx - half, cx + half };
        const float ys[2] = { cy - half, cy + half };
        const float zs[2] = { cz - half, cz + half };

        for (const auto& face : faces) {
            AppendDynamicFace(verts, indices, xs, ys, zs, face, dif, spc, wireTex, TRUE);
        }
    }
    FlushDynamicPolygons(verts, indices, wireTex, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    if (isPastePreview) {
        constexpr size_t kMaxGhostArrows = 128;
        size_t drawnArrows = 0;
        const unsigned int arrowCol = GetColor(110, 255, 175);
        SetUseLighting(FALSE);
        for (size_t i = 0; i < blocks.size() && drawnArrows < kMaxGhostArrows; i += step) {
            const auto& block = blocks[i];
            if (block.hasOrientation) {
                DrawOrientationIndicator(block.coord, block.facing, block.quarterTurn, voxelSize, arrowCol);
                ++drawnArrows;
            }
        }
        SetUseLighting(TRUE);
    }

    if (hasOffset) {
        MATRIX ident = MGetIdent();
        SetTransformToWorld(&ident);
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

