#include "core3d/ModelImportPreviewDraw.h"

#include "DxLib.h"
#include "core3d/DxRenderUtil.h"
#include <algorithm>

namespace Core3D {
namespace ModelImportPreviewDraw {

void DrawPreviewGrid(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;

    ScopedLighting noLight(false);
    const float y = -hy - 0.001f;

    // Outer 1-block reference grid with 1-block margin around footprint
    const unsigned int outerColor = GetColor(68, 74, 86);
    const float minX = -hx - 1.0f;
    const float maxX = hx + 1.0f;
    const float minZ = -hz - 1.0f;
    const float maxZ = hz + 1.0f;
    for (int i = -1; i <= static_cast<int>(fp.x) + 1; ++i) {
        const float px = -hx + static_cast<float>(i);
        DrawLine3D(VGet(px, y, minZ), VGet(px, y, maxZ), outerColor);
    }
    for (int i = -1; i <= static_cast<int>(fp.z) + 1; ++i) {
        const float pz = -hz + static_cast<float>(i);
        DrawLine3D(VGet(minX, y, pz), VGet(maxX, y, pz), outerColor);
    }

    // Inner sub-grid inside the footprint base (0.25-block increments for small footprints, 0.5 for larger)
    const unsigned int subColor = GetColor(95, 130, 155);
    const unsigned int blockLineColor = GetColor(135, 195, 225);
    const int subDiv = ((std::max)(fp.x, fp.z) <= 4) ? 4 : 2;
    const float step = 1.0f / static_cast<float>(subDiv);
    const int stepsX = static_cast<int>(fp.x) * subDiv;
    const int stepsZ = static_cast<int>(fp.z) * subDiv;
    for (int i = 0; i <= stepsX; ++i) {
        const float px = -hx + static_cast<float>(i) * step;
        const unsigned int col = (i % subDiv == 0) ? blockLineColor : subColor;
        DrawLine3D(VGet(px, y + 0.002f, -hz), VGet(px, y + 0.002f, hz), col);
    }
    for (int i = 0; i <= stepsZ; ++i) {
        const float pz = -hz + static_cast<float>(i) * step;
        const unsigned int col = (i % subDiv == 0) ? blockLineColor : subColor;
        DrawLine3D(VGet(-hx, y + 0.002f, pz), VGet(hx, y + 0.002f, pz), col);
    }
}

void DrawAdjacentBlockGuides(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;

    ScopedLighting noLight(false);
    const unsigned int guideColor = GetColor(72, 82, 96);
    // 1x1x1 reference block adjacent to -X bottom corner and below -Y center-min corner for scale comparison
    DrawCube3D(
        VGet(-hx - 1.0f, -hy, -hz),
        VGet(-hx, -hy + 1.0f, -hz + 1.0f),
        guideColor, guideColor, FALSE);
    DrawCube3D(
        VGet(-hx, -hy - 1.0f, -hz),
        VGet(-hx + 1.0f, -hy, -hz + 1.0f),
        guideColor, guideColor, FALSE);
}

void DrawFootprintFrame(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;
    const VECTOR bMin = VGet(-hx, -hy, -hz);
    const VECTOR bMax = VGet(hx, hy, hz);

    ScopedLighting noLight(false);
    {
        ScopedZWrite noZWrite(false);
        ScopedBlendMode blend(DX_BLENDMODE_ALPHA, 30);
        const unsigned int fillColor = GetColor(70, 210, 255);
        DrawCube3D(bMin, bMax, fillColor, GetColor(0, 0, 0), TRUE);
    }

    const unsigned int edgeColor = GetColor(80, 230, 255);
    DrawCube3D(bMin, bMax, edgeColor, edgeColor, FALSE);

    // Draw 1-block subdivision lines on outer faces when multi-block
    if (!fp.IsUnit()) {
        const unsigned int divColor = GetColor(55, 155, 190);
        for (int ix = 1; ix < static_cast<int>(fp.x); ++ix) {
            const float x = -hx + static_cast<float>(ix);
            DrawLine3D(VGet(x, -hy, -hz), VGet(x, hy, -hz), divColor);
            DrawLine3D(VGet(x, -hy,  hz), VGet(x, hy,  hz), divColor);
            DrawLine3D(VGet(x, -hy, -hz), VGet(x, -hy, hz), divColor);
            DrawLine3D(VGet(x,  hy, -hz), VGet(x,  hy, hz), divColor);
        }
        for (int iy = 1; iy < static_cast<int>(fp.y); ++iy) {
            const float y = -hy + static_cast<float>(iy);
            DrawLine3D(VGet(-hx, y, -hz), VGet( hx, y, -hz), divColor);
            DrawLine3D(VGet(-hx, y,  hz), VGet( hx, y,  hz), divColor);
            DrawLine3D(VGet(-hx, y, -hz), VGet(-hx, y,  hz), divColor);
            DrawLine3D(VGet( hx, y, -hz), VGet( hx, y,  hz), divColor);
        }
        for (int iz = 1; iz < static_cast<int>(fp.z); ++iz) {
            const float z = -hz + static_cast<float>(iz);
            DrawLine3D(VGet(-hx, -hy, z), VGet(-hx, hy, z), divColor);
            DrawLine3D(VGet( hx, -hy, z), VGet( hx, hy, z), divColor);
            DrawLine3D(VGet(-hx, -hy, z), VGet( hx, -hy, z), divColor);
            DrawLine3D(VGet(-hx,  hy, z), VGet( hx,  hy, z), divColor);
        }
    }
}

void DrawAxesAndFrontArrow(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;

    ScopedLighting noLight(false);
    const VECTOR o = VGet(0.0f, -hy + 0.002f, 0.0f);
    DrawLine3D(o, VGet(hx + 0.25f, o.y, 0.0f), GetColor(245, 90, 90));
    DrawLine3D(o, VGet(0.0f, hy + 0.25f, 0.0f), GetColor(95, 235, 115));
    DrawLine3D(o, VGet(0.0f, o.y, hz + 0.25f), GetColor(95, 160, 255));

    // Bright yellow front (+Z) indicator outside the +Z face
    const unsigned int frontColor = GetColor(255, 225, 75);
    const float y = -hy + 0.005f;
    const float zStart = hz + 0.05f;
    const float zEnd = hz + 0.45f;
    DrawLine3D(VGet(0.0f, y, zStart), VGet(0.0f, y, zEnd), frontColor);
    DrawLine3D(VGet(0.0f, y, zEnd), VGet(-0.14f, y, zEnd - 0.16f), frontColor);
    DrawLine3D(VGet(0.0f, y, zEnd), VGet(0.14f, y, zEnd - 0.16f), frontColor);
}

} // namespace ModelImportPreviewDraw
} // namespace Core3D

