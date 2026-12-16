#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "DxLib.h"
#include "core3d/BlockVisualResolver.h"
#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelFaceTable.h"
#include "core3d/VoxelFootprint.h"
#include "core3d/VoxelTransform.h"

namespace Core3D {

namespace {

void DrawOrientationIndicator(
    const VoxelCoord& coord,
    BlockFootprint footprint,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    float voxelSize,
    unsigned int arrowColor) {

    using namespace OrientationArrowLayout;
    const Mat4 world = GetVoxelWorldMatrix(coord, footprint, voxelSize, facing, quarterTurn);

    // Local forward is +Z, local up is +Y, local right is +X.
    const float stemLen = voxelSize * kStemLenRatio;
    const float headBase = voxelSize * kHeadBaseRatio;
    const float headHalfW = voxelSize * kLineHeadHalfWidthRatio;
    const float upMarkerLen = voxelSize * kUpMarkerLenRatio;

    const VECTOR center = ToDxVec(TransformPoint(world, Vec3(0.0f, 0.0f, 0.0f)));
    const VECTOR tip    = ToDxVec(TransformPoint(world, Vec3(0.0f, 0.0f, stemLen)));
    const VECTOR headL  = ToDxVec(TransformPoint(world, Vec3(-headHalfW, 0.0f, headBase)));
    const VECTOR headR  = ToDxVec(TransformPoint(world, Vec3( headHalfW, 0.0f, headBase)));
    const VECTOR upTip  = ToDxVec(TransformPoint(world, Vec3(0.0f, upMarkerLen, headBase * 0.5f)));
    const VECTOR upBase = ToDxVec(TransformPoint(world, Vec3(0.0f, 0.0f, headBase * 0.5f)));

    // Draw facing arrow and local-up tick to make both facing and 90-degree quarterTurn obvious.
    DrawLine3D(center, tip, arrowColor);
    DrawLine3D(tip, headL, arrowColor);
    DrawLine3D(tip, headR, arrowColor);
    DrawLine3D(upBase, upTip, GetColor(kUpColor.r, kUpColor.g, kUpColor.b));
}

} // namespace

void VoxelRenderer3D::DrawHoverPreview(
    const VoxelCoord& coord,
    BlockFacing facing,
    BlockQuarterTurn quarterTurn,
    bool hasOrientation,
    float voxelSize,
    HoverPreviewMode mode,
    BlockFootprint footprint) {

    const BlockFootprint fp = footprint.Sanitized();
    Vec3 pos1{}, pos2{};
    if (fp.IsUnit()) {
        MakeVoxelWorldAABB(coord, voxelSize, voxelSize * 0.51f, pos1, pos2);
    }
    else {
        const VoxelBounds occ = GetOccupiedBounds(coord, fp, facing, quarterTurn);
        BoundsToWorldAABB(occ, voxelSize, voxelSize * 0.51f, pos1, pos2);
    }

    unsigned int color = GetColor(80, 235, 255);
    switch (mode) {
        case HoverPreviewMode::Delete: color = GetColor(255, 75, 75);  break;
        case HoverPreviewMode::Select: color = GetColor(255, 165, 40); break;
        case HoverPreviewMode::Normal:
        default:                       color = GetColor(80, 235, 255); break;
    }

    ScopedLighting noLight(false);
    DrawCube3D(ToDxVec(pos1), ToDxVec(pos2), color, color, FALSE);
    if (mode == HoverPreviewMode::Normal && (hasOrientation || !fp.IsUnit())) {
        DrawOrientationIndicator(coord, fp, facing, quarterTurn, voxelSize, GetColor(80, 255, 160));
    }
}

void VoxelRenderer3D::DrawSimpleHoverPreview(
    const VoxelCoord& coord,
    float voxelSize,
    HoverPreviewMode mode) {

    DrawHoverPreview(coord, BlockFacing::North, BlockQuarterTurn::Deg0, false, voxelSize, mode);
}

void VoxelRenderer3D::DrawSelectedBlocks(
    const std::unordered_set<VoxelCoord, VoxelCoordHash>& coords,
    const VoxelMap& map,
    float voxelSize) {

    if (coords.empty()) {
        return;
    }

    std::unordered_set<VoxelCoord, VoxelCoordHash> unitCoords;
    std::vector<VoxelBounds> multiBounds;
    for (const auto& coord : coords) {
        const VoxelBlock* blk = map.FindBlock(coord);
        if (blk && !blk->footprint.IsUnit()) {
            multiBounds.push_back(GetBlockOccupiedBounds(*blk));
        }
        else {
            unitCoords.insert(coord);
        }
    }

    if (!unitCoords.empty()) {
        DrawSelectedBlocks(unitCoords, voxelSize);
    }
    if (!multiBounds.empty()) {
        const float pad = voxelSize * 0.53f;
        const unsigned int selColor = GetColor(255, 165, 35);
        ScopedLighting noLight(false);
        for (const auto& b : multiBounds) {
            Vec3 pos1{}, pos2{};
            BoundsToWorldAABB(b, voxelSize, pad, pos1, pos2);
            DrawCube3D(ToDxVec(pos1), ToDxVec(pos2), selColor, selColor, FALSE);
        }
    }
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
        ScopedLighting noLight(false);
        for (const auto& coord : coords) {
            Vec3 pos1{}, pos2{};
            MakeVoxelWorldAABB(coord, voxelSize, half, pos1, pos2);
            DrawCube3D(ToDxVec(pos1), ToDxVec(pos2), selColor, selColor, FALSE);
        }
        return;
    }

    DynamicMeshBatch& batch = GetScratchBatch();
    batch.Clear();

    const int wireTex = GetWireframeTextureHandle();
    const float half = voxelSize * 0.52f;
    const COLOR_U8 dif = GetColorU8(255, 175, 45, 255);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 255);

    ScopedLighting noLight(false);
    ScopedZWrite noZWrite(false);
    ScopedBlendMode alphaBlend(DX_BLENDMODE_ALPHA, 110);

    for (const auto& coord : coords) {
        const float cx = static_cast<float>(coord.x) * voxelSize;
        const float cy = static_cast<float>(coord.y) * voxelSize;
        const float cz = static_cast<float>(coord.z) * voxelSize;
        const float xs[2] = { cx - half, cx + half };
        const float ys[2] = { cy - half, cy + half };
        const float zs[2] = { cz - half, cz + half };
        for (const auto& face : kVoxelFaces) {
            const VoxelCoord nb{ coord.x + face.dx, coord.y + face.dy, coord.z + face.dz };
            if (coords.find(nb) != coords.end()) {
                continue;
            }
            batch.AppendIndexedCubeFace(xs, ys, zs, face, dif, spc, wireTex, TRUE);
        }
    }
    batch.FlushIndexed(wireTex, TRUE);
}

void VoxelRenderer3D::DrawBoundsBox(
    const VoxelBounds& bounds,
    float voxelSize,
    unsigned int edgeColor,
    bool drawFillOverlay) {

    Vec3 pos1{}, pos2{};
    BoundsToWorldAABB(bounds, voxelSize, voxelSize * 0.545f, pos1, pos2);
    const VECTOR dPos1 = ToDxVec(pos1);
    const VECTOR dPos2 = ToDxVec(pos2);

    ScopedLighting noLight(false);
    if (drawFillOverlay) {
        // Keep Z-write off for translucent overlays so interior cursors and far edges stay visible.
        ScopedZWrite noZWrite(false);
        ScopedBlendMode alphaBlend(DX_BLENDMODE_ALPHA, 55);
        DrawCube3D(dPos1, dPos2, edgeColor, GetColor(0, 0, 0), TRUE);
    }
    DrawCube3D(dPos1, dPos2, edgeColor, edgeColor, FALSE);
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

    const bool hasOffset = !coordOffset.IsZero();
    const MATRIX offsetMat = hasOffset
        ? MGetTranslate(VGet(
            static_cast<float>(coordOffset.x) * voxelSize,
            static_cast<float>(coordOffset.y) * voxelSize,
            static_cast<float>(coordOffset.z) * voxelSize))
        : MGetIdent();
    ScopedWorldTransform worldOffset(offsetMat, hasOffset);

    DynamicMeshBatch& batch = GetScratchBatch();
    batch.Clear();

    const int wireTex = GetWireframeTextureHandle();
    const float half = voxelSize * 0.495f;
    const COLOR_U8 spc = GetColorU8(30, 30, 30, 255);

    {
        ScopedBlendMode alphaBlend(DX_BLENDMODE_ALPHA, 125);
        std::unordered_map<std::string, ColorRGB> colorCache;
        constexpr ColorRGB kFallbackGhost{ 160, 220, 255 };
        for (size_t i = 0; i < blocks.size(); i += step) {
            const auto& block = blocks[i];
            ColorRGB rgb = kFallbackGhost;
            if (block.useCustomColor) {
                rgb = block.customColor;
            }
            else {
                auto it = colorCache.find(block.blockId);
                if (it != colorCache.end()) {
                    rgb = it->second;
                }
                else {
                    rgb = ResolveBlockColor(block, registry, kFallbackGhost);
                    colorCache.emplace(block.blockId, rgb);
                }
            }
            const COLOR_U8 dif = GetColorU8(rgb.r, rgb.g, rgb.b, 255);
            Vec3 bMin{}, bMax{};
            if (block.footprint.IsUnit()) {
                const float cx = static_cast<float>(block.coord.x) * voxelSize;
                const float cy = static_cast<float>(block.coord.y) * voxelSize;
                const float cz = static_cast<float>(block.coord.z) * voxelSize;
                bMin = Vec3(cx - half, cy - half, cz - half);
                bMax = Vec3(cx + half, cy + half, cz + half);
            }
            else {
                BoundsToWorldAABB(GetBlockOccupiedBounds(block), voxelSize, half, bMin, bMax);
            }
            const float xs[2] = { bMin.x, bMax.x };
            const float ys[2] = { bMin.y, bMax.y };
            const float zs[2] = { bMin.z, bMax.z };
            for (const auto& face : kVoxelFaces) {
                batch.AppendIndexedCubeFace(xs, ys, zs, face, dif, spc, wireTex, TRUE);
            }
        }
        batch.FlushIndexed(wireTex, TRUE);
    }

    if (isPastePreview) {
        constexpr size_t kMaxGhostArrows = 128;
        size_t drawnArrows = 0;
        const unsigned int arrowCol = GetColor(110, 255, 175);
        ScopedLighting noLight(false);
        for (size_t i = 0; i < blocks.size() && drawnArrows < kMaxGhostArrows; i += step) {
            const auto& block = blocks[i];
            if (block.hasOrientation || !block.footprint.IsUnit()) {
                DrawOrientationIndicator(block.coord, block.footprint, block.facing, block.quarterTurn, voxelSize, arrowCol);
                ++drawnArrows;
            }
        }
    }
}

} // namespace Core3D
