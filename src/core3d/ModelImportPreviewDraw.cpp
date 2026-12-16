#include "core3d/ModelImportPreviewDraw.h"

#include "core3d/RenderQueue3D.h"
#include "core3d/RenderUtil3D.h"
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
    const ColorU8 outerColor = MakeColorU8(68, 74, 86);
    const float minX = -hx - 1.0f;
    const float maxX = hx + 1.0f;
    const float minZ = -hz - 1.0f;
    const float maxZ = hz + 1.0f;
    for (int i = -1; i <= static_cast<int>(fp.x) + 1; ++i) {
        const float px = -hx + static_cast<float>(i);
        RenderQueue3D::AddLine(Vec3(px, y, minZ), Vec3(px, y, maxZ), outerColor);
    }
    for (int i = -1; i <= static_cast<int>(fp.z) + 1; ++i) {
        const float pz = -hz + static_cast<float>(i);
        RenderQueue3D::AddLine(Vec3(minX, y, pz), Vec3(maxX, y, pz), outerColor);
    }

    // Inner sub-grid inside the footprint base (0.25-block increments for small footprints, 0.5 for larger)
    const ColorU8 subColor = MakeColorU8(95, 130, 155);
    const ColorU8 blockLineColor = MakeColorU8(135, 195, 225);
    const int subDiv = ((std::max)(fp.x, fp.z) <= 4) ? 4 : 2;
    const float step = 1.0f / static_cast<float>(subDiv);
    const int stepsX = static_cast<int>(fp.x) * subDiv;
    const int stepsZ = static_cast<int>(fp.z) * subDiv;
    for (int i = 0; i <= stepsX; ++i) {
        const float px = -hx + static_cast<float>(i) * step;
        const ColorU8 col = (i % subDiv == 0) ? blockLineColor : subColor;
        RenderQueue3D::AddLine(Vec3(px, y + 0.002f, -hz), Vec3(px, y + 0.002f, hz), col);
    }
    for (int i = 0; i <= stepsZ; ++i) {
        const float pz = -hz + static_cast<float>(i) * step;
        const ColorU8 col = (i % subDiv == 0) ? blockLineColor : subColor;
        RenderQueue3D::AddLine(Vec3(-hx, y + 0.002f, pz), Vec3(hx, y + 0.002f, pz), col);
    }
}

void DrawAdjacentBlockGuides(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;

    ScopedLighting noLight(false);
    const ColorU8 guideColor = MakeColorU8(72, 82, 96);

    // 1x1x1 reference block adjacent to -X bottom corner and below -Y center-min corner for scale comparison
    RenderQueue3D::AddWireBox(
        Vec3(-hx - 1.0f, -hy, -hz),
        Vec3(-hx, -hy + 1.0f, -hz + 1.0f),
        guideColor);
    RenderQueue3D::AddWireBox(
        Vec3(-hx, -hy - 1.0f, -hz),
        Vec3(-hx + 1.0f, -hy, -hz + 1.0f),
        guideColor);
}

void DrawFootprintFrame(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;
    const Vec3 bMin(-hx, -hy, -hz);
    const Vec3 bMax(hx, hy, hz);

    ScopedLighting noLight(false);
    {
        ScopedZWrite noZWrite(false);
        RenderQueue3D::AddSolidBox(bMin, bMax, MakeColorU8(70, 210, 255), 30.0f / 255.0f);
    }

    RenderQueue3D::AddWireBox(bMin, bMax, MakeColorU8(80, 230, 255));

    // Draw 1-block subdivision lines on outer faces when multi-block
    if (!fp.IsUnit()) {
        const ColorU8 divColor = MakeColorU8(55, 155, 190);
        for (int ix = 1; ix < static_cast<int>(fp.x); ++ix) {
            const float x = -hx + static_cast<float>(ix);
            RenderQueue3D::AddLine(Vec3(x, -hy, -hz), Vec3(x, hy, -hz), divColor);
            RenderQueue3D::AddLine(Vec3(x, -hy,  hz), Vec3(x, hy,  hz), divColor);
            RenderQueue3D::AddLine(Vec3(x, -hy, -hz), Vec3(x, -hy, hz), divColor);
            RenderQueue3D::AddLine(Vec3(x,  hy, -hz), Vec3(x,  hy, hz), divColor);
        }
        for (int iy = 1; iy < static_cast<int>(fp.y); ++iy) {
            const float y = -hy + static_cast<float>(iy);
            RenderQueue3D::AddLine(Vec3(-hx, y, -hz), Vec3( hx, y, -hz), divColor);
            RenderQueue3D::AddLine(Vec3(-hx, y,  hz), Vec3( hx, y,  hz), divColor);
            RenderQueue3D::AddLine(Vec3(-hx, y, -hz), Vec3(-hx, y,  hz), divColor);
            RenderQueue3D::AddLine(Vec3( hx, y, -hz), Vec3( hx, y,  hz), divColor);
        }
        for (int iz = 1; iz < static_cast<int>(fp.z); ++iz) {
            const float z = -hz + static_cast<float>(iz);
            RenderQueue3D::AddLine(Vec3(-hx, -hy, z), Vec3(-hx, hy, z), divColor);
            RenderQueue3D::AddLine(Vec3( hx, -hy, z), Vec3( hx, hy, z), divColor);
            RenderQueue3D::AddLine(Vec3(-hx, -hy, z), Vec3( hx, -hy, z), divColor);
            RenderQueue3D::AddLine(Vec3(-hx,  hy, z), Vec3( hx,  hy, z), divColor);
        }
    }
}

void DrawAxesAndFrontArrow(BlockFootprint footprint) {
    const BlockFootprint fp = footprint.Sanitized();
    const float hx = static_cast<float>(fp.x) * 0.5f;
    const float hy = static_cast<float>(fp.y) * 0.5f;
    const float hz = static_cast<float>(fp.z) * 0.5f;

    ScopedLighting noLight(false);
    const Vec3 o(0.0f, -hy + 0.002f, 0.0f);
    RenderQueue3D::AddLine(o, Vec3(hx + 0.25f, o.y, 0.0f), MakeColorU8(245, 90, 90));
    RenderQueue3D::AddLine(o, Vec3(0.0f, hy + 0.25f, 0.0f), MakeColorU8(95, 235, 115));
    RenderQueue3D::AddLine(o, Vec3(0.0f, o.y, hz + 0.25f), MakeColorU8(95, 160, 255));

    // Bright yellow front (+Z) indicator outside the +Z face
    const ColorU8 frontColor = MakeColorU8(255, 225, 75);
    const float y = -hy + 0.005f;
    const float zStart = hz + 0.05f;
    const float zEnd = hz + 0.45f;
    RenderQueue3D::AddLine(Vec3(0.0f, y, zStart), Vec3(0.0f, y, zEnd), frontColor);
    RenderQueue3D::AddLine(Vec3(0.0f, y, zEnd), Vec3(-0.14f, y, zEnd - 0.16f), frontColor);
    RenderQueue3D::AddLine(Vec3(0.0f, y, zEnd), Vec3(0.14f, y, zEnd - 0.16f), frontColor);
}

} // namespace ModelImportPreviewDraw
} // namespace Core3D
