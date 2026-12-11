#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelGridRenderer.h"

#include "DxLib.h"
#include "core3d/DxRenderUtil.h"
#include "core3d/VoxelRenderer3D.h"
#include "core3d/VoxelTransform.h"

namespace Core3D {

namespace {

void DrawGridPlaneQuad(
    const VECTOR& p0, const VECTOR& p1, const VECTOR& p2, const VECTOR& p3,
    int r, int g, int b, int alpha) {

    const COLOR_U8 dif = GetColorU8(r, g, b, 255);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 0);
    const VECTOR norm = VGet(0.0f, 1.0f, 0.0f);

    ScopedBackCulling noCull(false);
    ScopedZWrite noZWrite(false);

    DynamicMeshBatch& batch = VoxelRenderer3D::GetScratchBatch();
    batch.Clear();
    batch.AppendQuad(p0, p1, p2, p3, dif, norm, spc);
    batch.FlushTriangles(DX_NONE_GRAPH, TRUE, alpha);
}

void DrawOriginAxes(float ox, float oy, float oz, float voxelSize, bool accent) {
    const float axisLen = voxelSize * 2.5f;
    const unsigned int xCol = accent ? GetColor(245, 85, 85) : GetColor(235, 70, 70);
    const unsigned int yCol = accent ? GetColor(85, 245, 110) : GetColor(70, 235, 95);
    const unsigned int zCol = accent ? GetColor(90, 165, 255) : GetColor(75, 145, 250);

    DrawLine3D(VGet(ox, oy, oz), VGet(ox + axisLen, oy, oz), xCol);
    DrawLine3D(VGet(ox, oy, oz), VGet(ox, oy + axisLen, oz), yCol);
    DrawLine3D(VGet(ox, oy, oz), VGet(ox, oy, oz + axisLen), zCol);
}

void DrawHorizontalGrid(
    int centerX, int centerZ, int planeGridY, float yBias, float voxelSize, int extent,
    int quadR, int quadG, int quadB, int quadAlpha,
    unsigned int minorColor, unsigned int majorColor, bool accentAxes) {

    const float planeY = (static_cast<float>(planeGridY) - 0.5f) * voxelSize;
    const float minX = (static_cast<float>(centerX - extent) - 0.5f) * voxelSize;
    const float maxX = (static_cast<float>(centerX + extent) + 0.5f) * voxelSize;
    const float minZ = (static_cast<float>(centerZ - extent) - 0.5f) * voxelSize;
    const float maxZ = (static_cast<float>(centerZ + extent) + 0.5f) * voxelSize;

    ScopedLighting noLight(false);
    DrawGridPlaneQuad(
        VGet(minX, planeY, minZ), VGet(maxX, planeY, minZ),
        VGet(maxX, planeY, maxZ), VGet(minX, planeY, maxZ),
        quadR, quadG, quadB, quadAlpha);

    for (int i = -extent; i <= extent + 1; ++i) {
        const unsigned int col = (i % 5 == 0) ? majorColor : minorColor;
        const float xPos = (static_cast<float>(centerX + i) - 0.5f) * voxelSize;
        const float zPos = (static_cast<float>(centerZ + i) - 0.5f) * voxelSize;
        DrawLine3D(VGet(minX, planeY, zPos), VGet(maxX, planeY, zPos), col);
        DrawLine3D(VGet(xPos, planeY, minZ), VGet(xPos, planeY, maxZ), col);
    }

    DrawOriginAxes(
        static_cast<float>(centerX) * voxelSize,
        planeY + yBias,
        static_cast<float>(centerZ) * voxelSize,
        voxelSize, accentAxes);
}

} // namespace

void VoxelGridRenderer::DrawGrid(int activeLayerY, float voxelSize, int gridHalfExtent) {
    DrawHorizontalGrid(
        0, 0, activeLayerY, 0.01f, voxelSize, gridHalfExtent,
        120, 125, 135, 48, GetColor(65, 68, 75), GetColor(105, 112, 125), false);
}

void VoxelGridRenderer::DrawBoundedGrid(
    const VoxelBounds& bounds, int activeLayerY, float voxelSize, bool drawGridPlane, int blockSubdivisionStep) {

    VECTOR boxMin{}, boxMax{};
    BoundsToWorldAABB(bounds, voxelSize, voxelSize * 0.5f, boxMin, boxMax);
    const float minX = boxMin.x, maxX = boxMax.x;
    const float minY = boxMin.y, maxY = boxMax.y;
    const float minZ = boxMin.z, maxZ = boxMax.z;
    const int sizeX = bounds.max.x - bounds.min.x + 1;
    const int sizeY = bounds.max.y - bounds.min.y + 1;
    const int sizeZ = bounds.max.z - bounds.min.z + 1;

    ScopedLighting noLight(false);

    if (drawGridPlane) {
        const float planeY = (static_cast<float>(activeLayerY) - 0.5f) * voxelSize;
        DrawGridPlaneQuad(
            VGet(minX, planeY, minZ), VGet(maxX, planeY, minZ),
            VGet(maxX, planeY, maxZ), VGet(minX, planeY, maxZ),
            110, 125, 145, 44);

        const unsigned int minorColor = GetColor(68, 74, 86);
        const unsigned int majorColor = GetColor(115, 130, 152);
        const unsigned int blockDivColor = GetColor(90, 210, 255);

        for (int ix = 0; ix <= sizeX; ++ix) {
            const float xPos = minX + static_cast<float>(ix) * voxelSize;
            const bool isBlockDiv = (blockSubdivisionStep > 0 && ix > 0 && ix < sizeX && (ix % blockSubdivisionStep == 0));
            const unsigned int col = isBlockDiv ? blockDivColor : ((ix % 4 == 0 || ix == sizeX) ? majorColor : minorColor);
            DrawLine3D(VGet(xPos, planeY, minZ), VGet(xPos, planeY, maxZ), col);
        }
        for (int iz = 0; iz <= sizeZ; ++iz) {
            const float zPos = minZ + static_cast<float>(iz) * voxelSize;
            const bool isBlockDiv = (blockSubdivisionStep > 0 && iz > 0 && iz < sizeZ && (iz % blockSubdivisionStep == 0));
            const unsigned int col = isBlockDiv ? blockDivColor : ((iz % 4 == 0 || iz == sizeZ) ? majorColor : minorColor);
            DrawLine3D(VGet(minX, planeY, zPos), VGet(maxX, planeY, zPos), col);
        }
    }

    // Outer boundary frame
    const unsigned int frameColor = GetColor(125, 200, 255);
    DrawCube3D(VGet(minX, minY, minZ), VGet(maxX, maxY, maxZ), frameColor, frameColor, FALSE);

    // 1-map-block subdivision guides on the outer boundary frame for multi-block editing
    if (blockSubdivisionStep > 0) {
        const unsigned int divColor = GetColor(70, 155, 205);
        for (int ix = blockSubdivisionStep; ix < sizeX; ix += blockSubdivisionStep) {
            const float x = minX + static_cast<float>(ix) * voxelSize;
            DrawLine3D(VGet(x, minY, minZ), VGet(x, maxY, minZ), divColor);
            DrawLine3D(VGet(x, minY, maxZ), VGet(x, maxY, maxZ), divColor);
            DrawLine3D(VGet(x, minY, minZ), VGet(x, minY, maxZ), divColor);
            DrawLine3D(VGet(x, maxY, minZ), VGet(x, maxY, maxZ), divColor);
        }
        for (int iy = blockSubdivisionStep; iy < sizeY; iy += blockSubdivisionStep) {
            const float y = minY + static_cast<float>(iy) * voxelSize;
            DrawLine3D(VGet(minX, y, minZ), VGet(maxX, y, minZ), divColor);
            DrawLine3D(VGet(minX, y, maxZ), VGet(maxX, y, maxZ), divColor);
            DrawLine3D(VGet(minX, y, minZ), VGet(minX, y, maxZ), divColor);
            DrawLine3D(VGet(maxX, y, minZ), VGet(maxX, y, maxZ), divColor);
        }
        for (int iz = blockSubdivisionStep; iz < sizeZ; iz += blockSubdivisionStep) {
            const float z = minZ + static_cast<float>(iz) * voxelSize;
            DrawLine3D(VGet(minX, minY, z), VGet(minX, maxY, z), divColor);
            DrawLine3D(VGet(maxX, minY, z), VGet(maxX, maxY, z), divColor);
            DrawLine3D(VGet(minX, minY, z), VGet(maxX, minY, z), divColor);
            DrawLine3D(VGet(minX, maxY, z), VGet(maxX, maxY, z), divColor);
        }
    }

    // Front (+Z / North) orientation guide arrow outside the front face on the bottom plane
    const float midX = (minX + maxX) * 0.5f;
    const float arrowLen = (maxZ - minZ) * 0.22f;
    const float arrowHalfW = (maxX - minX) * 0.12f;
    const float arrowBaseZ = maxZ + voxelSize * 0.35f;
    const float arrowTipZ = arrowBaseZ + arrowLen;
    const unsigned int frontColor = GetColor(255, 215, 85);
    DrawLine3D(VGet(midX, minY, arrowBaseZ), VGet(midX, minY, arrowTipZ), frontColor);
    DrawLine3D(VGet(midX, minY, arrowTipZ), VGet(midX - arrowHalfW, minY, arrowTipZ - arrowLen * 0.45f), frontColor);
    DrawLine3D(VGet(midX, minY, arrowTipZ), VGet(midX + arrowHalfW, minY, arrowTipZ - arrowLen * 0.45f), frontColor);

    DrawOriginAxes(minX, minY + 0.01f, minZ, voxelSize, true);
}

void VoxelGridRenderer::DrawFillOriginGrid(const VoxelCoord& origin, float voxelSize, int gridHalfExtent) {
    DrawHorizontalGrid(
        origin.x, origin.z, origin.y, 0.015f, voxelSize, gridHalfExtent,
        95, 130, 145, 52, GetColor(55, 92, 108), GetColor(90, 170, 200), true);
}

void VoxelGridRenderer::DrawFillVerticalGrid(
    const VoxelCoord& origin, const VoxelCoord& planeEnd, int currentY,
    bool useXYPlane, float voxelSize, int gridHalfExtent) {

    const int hExtent = (gridHalfExtent < 8) ? gridHalfExtent : 8;
    const int vExtent = gridHalfExtent;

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

    // Anchor plane to the outer face of the origin block so it never penetrates the fill region.
    const int centerH = useXYPlane ? origin.x : origin.z;
    const int endH = useXYPlane ? planeEnd.x : planeEnd.z;
    const float sideFixed = ((useXYPlane ? planeEnd.z : planeEnd.x) >= (useXYPlane ? origin.z : origin.x)) ? -0.51f : 0.51f;
    const float fixedCoord = (static_cast<float>(useXYPlane ? origin.z : origin.x) + sideFixed) * voxelSize;

    const float minH = (static_cast<float>(centerH - hExtent) - 0.5f) * voxelSize;
    const float maxH = (static_cast<float>(centerH + hExtent) + 0.5f) * voxelSize;
    const float originEdgeH = (static_cast<float>(centerH) + ((endH >= centerH) ? -0.5f : 0.5f)) * voxelSize;

    auto makePt = [&](float h, float y) -> VECTOR {
        return useXYPlane ? VGet(h, y, fixedCoord) : VGet(fixedCoord, y, h);
    };

    ScopedLighting noLight(false);
    DrawGridPlaneQuad(
        makePt(minH, minY), makePt(maxH, minY), makePt(maxH, maxY), makePt(minH, maxY),
        95, 140, 130, 56);

    for (int i = -hExtent; i <= hExtent + 1; ++i) {
        const unsigned int col = (i % 5 == 0) ? majorColor : minorColor;
        const float hPos = (static_cast<float>(centerH + i) - 0.5f) * voxelSize;
        DrawLine3D(makePt(hPos, minY), makePt(hPos, maxY), col);
    }
    for (int j = -vExtent; j <= vExtent + 1; ++j) {
        const unsigned int col = (j % 5 == 0) ? majorColor : minorColor;
        const float yPos = (static_cast<float>(origin.y + j) - 0.5f) * voxelSize;
        DrawLine3D(makePt(minH, yPos), makePt(maxH, yPos), col);
    }

    DrawLine3D(makePt(originEdgeH, minY), makePt(originEdgeH, maxY), axisYColor);
    DrawLine3D(makePt(minH, baseLineY), makePt(maxH, baseLineY), baseYColor);
    DrawLine3D(makePt(minH, activeLineY), makePt(maxH, activeLineY), activeYColor);
}

} // namespace Core3D
