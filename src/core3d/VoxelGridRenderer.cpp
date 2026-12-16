#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelGridRenderer.h"

#include "core3d/RenderQueue3D.h"
#include "core3d/RenderUtil3D.h"
#include "core3d/VoxelRenderer3D.h"
#include "core3d/VoxelTransform.h"

namespace Core3D {

namespace {

void DrawGridPlaneQuad(
    const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
    int r, int g, int b, int alpha) {

    const ColorU8 dif = MakeColorU8(r, g, b, 255);
    const Vec3 norm(0.0f, 1.0f, 0.0f);

    ScopedBackCulling noCull(false);
    ScopedZWrite noZWrite(false);

    DynamicMeshBatch& batch = VoxelRenderer3D::GetScratchBatch();
    batch.Clear();
    batch.AppendQuad(p0, p1, p2, p3, dif, norm);
    batch.FlushTriangles(false, alpha);
}

void DrawOriginAxes(float ox, float oy, float oz, float voxelSize, bool accent) {
    const float axisLen = voxelSize * 2.5f;
    const ColorU8 xCol = accent ? MakeColorU8(245, 85, 85) : MakeColorU8(235, 70, 70);
    const ColorU8 yCol = accent ? MakeColorU8(85, 245, 110) : MakeColorU8(70, 235, 95);
    const ColorU8 zCol = accent ? MakeColorU8(90, 165, 255) : MakeColorU8(75, 145, 250);

    RenderQueue3D::AddLine(Vec3(ox, oy, oz), Vec3(ox + axisLen, oy, oz), xCol);
    RenderQueue3D::AddLine(Vec3(ox, oy, oz), Vec3(ox, oy + axisLen, oz), yCol);
    RenderQueue3D::AddLine(Vec3(ox, oy, oz), Vec3(ox, oy, oz + axisLen), zCol);
}

void DrawHorizontalGrid(
    int centerX, int centerZ, int planeGridY, float yBias, float voxelSize, int extent,
    int quadR, int quadG, int quadB, int quadAlpha,
    ColorU8 minorColor, ColorU8 majorColor, bool accentAxes) {

    const float planeY = (static_cast<float>(planeGridY) - 0.5f) * voxelSize;
    const float minX = (static_cast<float>(centerX - extent) - 0.5f) * voxelSize;
    const float maxX = (static_cast<float>(centerX + extent) + 0.5f) * voxelSize;
    const float minZ = (static_cast<float>(centerZ - extent) - 0.5f) * voxelSize;
    const float maxZ = (static_cast<float>(centerZ + extent) + 0.5f) * voxelSize;

    ScopedLighting noLight(false);
    DrawGridPlaneQuad(
        Vec3(minX, planeY, minZ), Vec3(maxX, planeY, minZ),
        Vec3(maxX, planeY, maxZ), Vec3(minX, planeY, maxZ),
        quadR, quadG, quadB, quadAlpha);

    for (int i = -extent; i <= extent + 1; ++i) {
        const ColorU8 col = (i % 5 == 0) ? majorColor : minorColor;
        const float xPos = (static_cast<float>(centerX + i) - 0.5f) * voxelSize;
        const float zPos = (static_cast<float>(centerZ + i) - 0.5f) * voxelSize;
        RenderQueue3D::AddLine(Vec3(minX, planeY, zPos), Vec3(maxX, planeY, zPos), col);
        RenderQueue3D::AddLine(Vec3(xPos, planeY, minZ), Vec3(xPos, planeY, maxZ), col);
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
        120, 125, 135, 48, MakeColorU8(65, 68, 75), MakeColorU8(105, 112, 125), false);
}

void VoxelGridRenderer::DrawBoundedGrid(
    const VoxelBounds& bounds, int activeLayerY, float voxelSize, bool drawGridPlane, int blockSubdivisionStep) {

    Vec3 boxMin{}, boxMax{};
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
            Vec3(minX, planeY, minZ), Vec3(maxX, planeY, minZ),
            Vec3(maxX, planeY, maxZ), Vec3(minX, planeY, maxZ),
            110, 125, 145, 44);

        const ColorU8 minorColor = MakeColorU8(68, 74, 86);
        const ColorU8 majorColor = MakeColorU8(115, 130, 152);
        const ColorU8 blockDivColor = MakeColorU8(90, 210, 255);

        for (int ix = 0; ix <= sizeX; ++ix) {
            const float xPos = minX + static_cast<float>(ix) * voxelSize;
            const bool isBlockDiv = (blockSubdivisionStep > 0 && ix > 0 && ix < sizeX && (ix % blockSubdivisionStep == 0));
            const ColorU8 col = isBlockDiv ? blockDivColor : ((ix % 4 == 0 || ix == sizeX) ? majorColor : minorColor);
            RenderQueue3D::AddLine(Vec3(xPos, planeY, minZ), Vec3(xPos, planeY, maxZ), col);
        }
        for (int iz = 0; iz <= sizeZ; ++iz) {
            const float zPos = minZ + static_cast<float>(iz) * voxelSize;
            const bool isBlockDiv = (blockSubdivisionStep > 0 && iz > 0 && iz < sizeZ && (iz % blockSubdivisionStep == 0));
            const ColorU8 col = isBlockDiv ? blockDivColor : ((iz % 4 == 0 || iz == sizeZ) ? majorColor : minorColor);
            RenderQueue3D::AddLine(Vec3(minX, planeY, zPos), Vec3(maxX, planeY, zPos), col);
        }
    }

    // Outer boundary frame
    RenderQueue3D::AddWireBox(boxMin, boxMax, MakeColorU8(125, 200, 255));

    // 1-map-block subdivision guides on the outer boundary frame for multi-block editing
    if (blockSubdivisionStep > 0) {
        const ColorU8 divColor = MakeColorU8(70, 155, 205);
        for (int ix = blockSubdivisionStep; ix < sizeX; ix += blockSubdivisionStep) {
            const float x = minX + static_cast<float>(ix) * voxelSize;
            RenderQueue3D::AddLine(Vec3(x, minY, minZ), Vec3(x, maxY, minZ), divColor);
            RenderQueue3D::AddLine(Vec3(x, minY, maxZ), Vec3(x, maxY, maxZ), divColor);
            RenderQueue3D::AddLine(Vec3(x, minY, minZ), Vec3(x, minY, maxZ), divColor);
            RenderQueue3D::AddLine(Vec3(x, maxY, minZ), Vec3(x, maxY, maxZ), divColor);
        }
        for (int iy = blockSubdivisionStep; iy < sizeY; iy += blockSubdivisionStep) {
            const float y = minY + static_cast<float>(iy) * voxelSize;
            RenderQueue3D::AddLine(Vec3(minX, y, minZ), Vec3(maxX, y, minZ), divColor);
            RenderQueue3D::AddLine(Vec3(minX, y, maxZ), Vec3(maxX, y, maxZ), divColor);
            RenderQueue3D::AddLine(Vec3(minX, y, minZ), Vec3(minX, y, maxZ), divColor);
            RenderQueue3D::AddLine(Vec3(maxX, y, minZ), Vec3(maxX, y, maxZ), divColor);
        }
        for (int iz = blockSubdivisionStep; iz < sizeZ; iz += blockSubdivisionStep) {
            const float z = minZ + static_cast<float>(iz) * voxelSize;
            RenderQueue3D::AddLine(Vec3(minX, minY, z), Vec3(minX, maxY, z), divColor);
            RenderQueue3D::AddLine(Vec3(maxX, minY, z), Vec3(maxX, maxY, z), divColor);
            RenderQueue3D::AddLine(Vec3(minX, minY, z), Vec3(maxX, minY, z), divColor);
            RenderQueue3D::AddLine(Vec3(minX, maxY, z), Vec3(maxX, maxY, z), divColor);
        }
    }

    // Front (+Z / North) orientation guide arrow outside the front face on the bottom plane
    const float midX = (minX + maxX) * 0.5f;
    const float arrowLen = (maxZ - minZ) * 0.22f;
    const float arrowHalfW = (maxX - minX) * 0.12f;
    const float arrowBaseZ = maxZ + voxelSize * 0.35f;
    const float arrowTipZ = arrowBaseZ + arrowLen;
    const ColorU8 frontColor = MakeColorU8(255, 215, 85);
    RenderQueue3D::AddLine(Vec3(midX, minY, arrowBaseZ), Vec3(midX, minY, arrowTipZ), frontColor);
    RenderQueue3D::AddLine(Vec3(midX, minY, arrowTipZ), Vec3(midX - arrowHalfW, minY, arrowTipZ - arrowLen * 0.45f), frontColor);
    RenderQueue3D::AddLine(Vec3(midX, minY, arrowTipZ), Vec3(midX + arrowHalfW, minY, arrowTipZ - arrowLen * 0.45f), frontColor);

    DrawOriginAxes(minX, minY + 0.01f, minZ, voxelSize, true);
}

void VoxelGridRenderer::DrawFillOriginGrid(const VoxelCoord& origin, float voxelSize, int gridHalfExtent) {
    DrawHorizontalGrid(
        origin.x, origin.z, origin.y, 0.015f, voxelSize, gridHalfExtent,
        95, 130, 145, 52, MakeColorU8(55, 92, 108), MakeColorU8(90, 170, 200), true);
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

    const ColorU8 minorColor = MakeColorU8(55, 108, 95);
    const ColorU8 majorColor = MakeColorU8(92, 192, 165);
    const ColorU8 baseYColor = MakeColorU8(255, 215, 80);
    const ColorU8 activeYColor = MakeColorU8(90, 245, 255);
    const ColorU8 axisYColor = MakeColorU8(95, 255, 130);

    // Anchor plane to the outer face of the origin block so it never penetrates the fill region.
    const int centerH = useXYPlane ? origin.x : origin.z;
    const int endH = useXYPlane ? planeEnd.x : planeEnd.z;
    const float sideFixed = ((useXYPlane ? planeEnd.z : planeEnd.x) >= (useXYPlane ? origin.z : origin.x)) ? -0.51f : 0.51f;
    const float fixedCoord = (static_cast<float>(useXYPlane ? origin.z : origin.x) + sideFixed) * voxelSize;

    const float minH = (static_cast<float>(centerH - hExtent) - 0.5f) * voxelSize;
    const float maxH = (static_cast<float>(centerH + hExtent) + 0.5f) * voxelSize;
    const float originEdgeH = (static_cast<float>(centerH) + ((endH >= centerH) ? -0.5f : 0.5f)) * voxelSize;

    auto makePt = [&](float h, float y) -> Vec3 {
        return useXYPlane ? Vec3(h, y, fixedCoord) : Vec3(fixedCoord, y, h);
    };

    ScopedLighting noLight(false);
    DrawGridPlaneQuad(
        makePt(minH, minY), makePt(maxH, minY), makePt(maxH, maxY), makePt(minH, maxY),
        95, 140, 130, 56);

    for (int i = -hExtent; i <= hExtent + 1; ++i) {
        const ColorU8 col = (i % 5 == 0) ? majorColor : minorColor;
        const float hPos = (static_cast<float>(centerH + i) - 0.5f) * voxelSize;
        RenderQueue3D::AddLine(makePt(hPos, minY), makePt(hPos, maxY), col);
    }
    for (int j = -vExtent; j <= vExtent + 1; ++j) {
        const ColorU8 col = (j % 5 == 0) ? majorColor : minorColor;
        const float yPos = (static_cast<float>(origin.y + j) - 0.5f) * voxelSize;
        RenderQueue3D::AddLine(makePt(minH, yPos), makePt(maxH, yPos), col);
    }

    RenderQueue3D::AddLine(makePt(originEdgeH, minY), makePt(originEdgeH, maxY), axisYColor);
    RenderQueue3D::AddLine(makePt(minH, baseLineY), makePt(maxH, baseLineY), baseYColor);
    RenderQueue3D::AddLine(makePt(minH, activeLineY), makePt(maxH, activeLineY), activeYColor);
}

} // namespace Core3D
