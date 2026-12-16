#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelRenderer3D.h"

#include "core3d/BlockVisualResolver.h"
#include "core3d/RenderQueue3D.h"
#include "core3d/RenderUtil3D.h"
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
    ColorU8 arrowColor) {

    using namespace OrientationArrowLayout;
    const Mat4 world = GetVoxelWorldMatrix(coord, footprint, voxelSize, facing, quarterTurn);

    // Local forward is +Z, local up is +Y, local right is +X.
    const float stemLen = voxelSize * kStemLenRatio;
    const float headBase = voxelSize * kHeadBaseRatio;
    const float headHalfW = voxelSize * kLineHeadHalfWidthRatio;
    const float upMarkerLen = voxelSize * kUpMarkerLenRatio;

    const Vec3 center = TransformPoint(world, Vec3(0.0f, 0.0f, 0.0f));
    const Vec3 tip    = TransformPoint(world, Vec3(0.0f, 0.0f, stemLen));
    const Vec3 headL  = TransformPoint(world, Vec3(-headHalfW, 0.0f, headBase));
    const Vec3 headR  = TransformPoint(world, Vec3( headHalfW, 0.0f, headBase));
    const Vec3 upTip  = TransformPoint(world, Vec3(0.0f, upMarkerLen, headBase * 0.5f));
    const Vec3 upBase = TransformPoint(world, Vec3(0.0f, 0.0f, headBase * 0.5f));

    // Draw facing arrow and local-up tick to make both facing and 90-degree quarterTurn obvious.
    RenderQueue3D::AddLine(center, tip, arrowColor);
    RenderQueue3D::AddLine(tip, headL, arrowColor);
    RenderQueue3D::AddLine(tip, headR, arrowColor);
    RenderQueue3D::AddLine(upBase, upTip, MakeColorU8(kUpColor.r, kUpColor.g, kUpColor.b));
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

    ColorU8 color = MakeColorU8(80, 235, 255);
    switch (mode) {
        case HoverPreviewMode::Delete: color = MakeColorU8(255, 75, 75);  break;
        case HoverPreviewMode::Select: color = MakeColorU8(255, 165, 40); break;
        case HoverPreviewMode::Normal:
        default:                       color = MakeColorU8(80, 235, 255); break;
    }

    ScopedLighting noLight(false);
    RenderQueue3D::AddWireBox(pos1, pos2, color);
    if (mode == HoverPreviewMode::Normal && (hasOrientation || !fp.IsUnit())) {
        DrawOrientationIndicator(coord, fp, facing, quarterTurn, voxelSize, MakeColorU8(80, 255, 160));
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
        const ColorU8 selColor = MakeColorU8(255, 165, 35);
        ScopedLighting noLight(false);
        for (const auto& b : multiBounds) {
            Vec3 pos1{}, pos2{};
            BoundsToWorldAABB(b, voxelSize, pad, pos1, pos2);
            RenderQueue3D::AddWireBox(pos1, pos2, selColor);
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
        const ColorU8 selColor = MakeColorU8(255, 165, 35);
        ScopedLighting noLight(false);
        for (const auto& coord : coords) {
            Vec3 pos1{}, pos2{};
            MakeVoxelWorldAABB(coord, voxelSize, half, pos1, pos2);
            RenderQueue3D::AddWireBox(pos1, pos2, selColor);
        }
        return;
    }

    DynamicMeshBatch& batch = GetScratchBatch();
    batch.Clear();

    const float half = voxelSize * 0.52f;
    const ColorU8 dif = MakeColorU8(255, 175, 45, 255);

    ScopedLighting noLight(false);
    ScopedZWrite noZWrite(false);
    ScopedAlphaBlend alphaBlend(110);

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
            batch.AppendIndexedCubeFace(xs, ys, zs, face, dif, true);
        }
    }
    batch.FlushIndexed(true);
}

void VoxelRenderer3D::DrawBoundsBox(
    const VoxelBounds& bounds,
    float voxelSize,
    ColorU8 edgeColor,
    bool drawFillOverlay) {

    Vec3 pos1{}, pos2{};
    BoundsToWorldAABB(bounds, voxelSize, voxelSize * 0.545f, pos1, pos2);

    ScopedLighting noLight(false);
    if (drawFillOverlay) {
        // Keep Z-write off for translucent overlays so interior cursors and far edges stay visible.
        ScopedZWrite noZWrite(false);
        RenderQueue3D::AddSolidBox(pos1, pos2, edgeColor, 55.0f / 255.0f);
    }
    RenderQueue3D::AddWireBox(pos1, pos2, edgeColor);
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
    const Mat4 offsetMat = hasOffset
        ? Mat4Translate(Vec3(
            static_cast<float>(coordOffset.x) * voxelSize,
            static_cast<float>(coordOffset.y) * voxelSize,
            static_cast<float>(coordOffset.z) * voxelSize))
        : Mat4Identity();
    ScopedWorldTransform worldOffset(offsetMat, hasOffset);

    DynamicMeshBatch& batch = GetScratchBatch();
    batch.Clear();

    const float half = voxelSize * 0.495f;
    {
        ScopedAlphaBlend alphaBlend(125);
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
            const ColorU8 dif = MakeColorU8(rgb.r, rgb.g, rgb.b, 255);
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
                batch.AppendIndexedCubeFace(xs, ys, zs, face, dif, true);
            }
        }
        batch.FlushIndexed(true);
    }

    if (isPastePreview) {
        constexpr size_t kMaxGhostArrows = 128;
        size_t drawnArrows = 0;
        const ColorU8 arrowCol = MakeColorU8(110, 255, 175);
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
