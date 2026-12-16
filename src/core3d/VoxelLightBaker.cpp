#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/VoxelLightBaker.h"

#include "core3d/VoxelFaceTable.h"
#include <algorithm>
#include <cmath>

namespace Core3D {
namespace VoxelLightBaker {

namespace {

// Lightweight directional shading based on face normal (no GPU directional lights needed).
float ComputeDirectionalShade(const Vec3& n) noexcept {
    const float up = std::clamp(n.y, -1.0f, 1.0f);
    const float side = 0.06f * n.x - 0.04f * n.z;
    if (up >= 0.0f) {
        return std::clamp(0.84f + 0.16f * up + side, 0.58f, 1.0f);
    }
    return std::clamp(0.84f + 0.14f * up + side, 0.68f, 1.0f);
}

inline int VecToFaceDir(int dx, int dy, int dz) noexcept {
    if (dx > 0) return 3; // +X
    if (dx < 0) return 2; // -X
    if (dy > 0) return 4; // +Y
    if (dy < 0) return 5; // -Y
    if (dz > 0) return 1; // +Z
    return 0;             // -Z
}

inline int DominantWorldFace(const Vec3& n) noexcept {
    const float ax = std::abs(n.x);
    const float ay = std::abs(n.y);
    const float az = std::abs(n.z);
    if (ax >= ay && ax >= az) return (n.x >= 0.0f) ? 3 : 2;
    if (ay >= az)             return (n.y >= 0.0f) ? 4 : 5;
    return (n.z >= 0.0f) ? 1 : 0;
}

// Occlusion-aware 4-cell average at a face corner (du, dv in {-1, +1}) matching 3DUpGame.
LightRGB SampleSmoothCornerLight(
    const VoxelLightGrid& grid,
    const VoxelCoord& blockCoord,
    int worldFace,
    int du,
    int dv) noexcept {

    const auto& f = kVoxelFaces[worldFace];
    const VoxelCoord base{ blockCoord.x + f.dx, blockCoord.y + f.dy, blockCoord.z + f.dz };

    int uOff[3] = { 0, 0, 0 };
    int vOff[3] = { 0, 0, 0 };
    uOff[f.uAxis] = du;
    vOff[f.vAxis] = dv;
    const int dirU = VecToFaceDir(uOff[0], uOff[1], uOff[2]);
    const int dirV = VecToFaceDir(vOff[0], vOff[1], vOff[2]);

    const VoxelCoord cU{ base.x + uOff[0], base.y + uOff[1], base.z + uOff[2] };
    const VoxelCoord cV{ base.x + vOff[0], base.y + vOff[1], base.z + vOff[2] };
    const VoxelCoord cUV{ base.x + uOff[0] + vOff[0], base.y + uOff[1] + vOff[1], base.z + uOff[2] + vOff[2] };

    const uint8_t baseMask = grid.GetFaceMask(base);
    const uint8_t maskU = grid.GetFaceMask(cU);
    const uint8_t maskV = grid.GetFaceMask(cV);
    const uint8_t maskUV = grid.GetFaceMask(cUV);

    const bool sideUBlocked = (maskU == kAllVoxelFacesMask) ||
        ((baseMask & (1u << dirU)) != 0u) || ((maskU & (1u << (dirU ^ 1))) != 0u);
    const bool sideVBlocked = (maskV == kAllVoxelFacesMask) ||
        ((baseMask & (1u << dirV)) != 0u) || ((maskV & (1u << (dirV ^ 1))) != 0u);

    bool diagBlocked = (sideUBlocked && sideVBlocked) || (maskUV == kAllVoxelFacesMask);
    if (!diagBlocked) {
        const bool viaUOpen = !sideUBlocked &&
            ((maskU & (1u << dirV)) == 0u) && ((maskUV & (1u << (dirV ^ 1))) == 0u);
        const bool viaVOpen = !sideVBlocked &&
            ((maskV & (1u << dirU)) == 0u) && ((maskUV & (1u << (dirU ^ 1))) == 0u);
        diagBlocked = !(viaUOpen || viaVOpen);
    }

    LightRGB sum = grid.GetCellLight(base);
    float count = 1.0f;
    if (!sideUBlocked) { const LightRGB l = grid.GetCellLight(cU); sum.r += l.r; sum.g += l.g; sum.b += l.b; count += 1.0f; }
    if (!sideVBlocked) { const LightRGB l = grid.GetCellLight(cV); sum.r += l.r; sum.g += l.g; sum.b += l.b; count += 1.0f; }
    if (!diagBlocked)  { const LightRGB l = grid.GetCellLight(cUV); sum.r += l.r; sum.g += l.g; sum.b += l.b; count += 1.0f; }

    const float inv = 1.0f / count;
    return { sum.r * inv, sum.g * inv, sum.b * inv };
}

inline LightRGB BilerpLight(
    const LightRGB& c00, const LightRGB& c01,
    const LightRGB& c10, const LightRGB& c11,
    float tu, float tv) noexcept {
    const float w00 = (1.0f - tu) * (1.0f - tv);
    const float w01 = (1.0f - tu) * tv;
    const float w10 = tu * (1.0f - tv);
    const float w11 = tu * tv;
    return {
        c00.r * w00 + c01.r * w01 + c10.r * w10 + c11.r * w11,
        c00.g * w00 + c01.g * w01 + c10.g * w10 + c11.g * w11,
        c00.b * w00 + c01.b * w01 + c10.b * w10 + c11.b * w11
    };
}

} // namespace

void BakeBlockVertices(
    std::vector<Vertex3D>& vertices,
    size_t startIndex,
    const VoxelCoord& blockCoord,
    const ChunkBuildLightingParams& params) {

    if (!params.bakeLighting || startIndex >= vertices.size()) {
        return;
    }

    const float ambient = 0.06f + 0.94f * std::clamp(params.ambientBrightness, 0.05f, 1.0f);
    const bool hasGrid = (params.lightGrid != nullptr && params.lightGrid->HasLitCells());
    const float invS = (params.voxelSize > 1e-6f) ? (1.0f / params.voxelSize) : 1.0f;

    bool faceCached[6] = {};
    LightRGB corners[6][4]{};
    LightRGB selfLight{};
    if (hasGrid) {
        selfLight = params.lightGrid->GetCellLight(blockCoord);
    }

    for (size_t i = startIndex; i < vertices.size(); ++i) {
        Vertex3D& v = vertices[i];
        const float base = ComputeDirectionalShade(v.norm) * ambient;
        float lr = base;
        float lg = base;
        float lb = base;

        if (hasGrid) {
            const int wf = DominantWorldFace(v.norm);
            if (!faceCached[wf]) {
                corners[wf][0] = SampleSmoothCornerLight(*params.lightGrid, blockCoord, wf, -1, -1);
                corners[wf][1] = SampleSmoothCornerLight(*params.lightGrid, blockCoord, wf, -1,  1);
                corners[wf][2] = SampleSmoothCornerLight(*params.lightGrid, blockCoord, wf,  1, -1);
                corners[wf][3] = SampleSmoothCornerLight(*params.lightGrid, blockCoord, wf,  1,  1);
                faceCached[wf] = true;
            }

            const float rel[3] = {
                v.pos.x * invS - static_cast<float>(blockCoord.x),
                v.pos.y * invS - static_cast<float>(blockCoord.y),
                v.pos.z * invS - static_cast<float>(blockCoord.z)
            };
            const auto& f = kVoxelFaces[wf];
            const float tu = std::clamp(rel[f.uAxis] + 0.5f, 0.0f, 1.0f);
            const float tv = std::clamp(rel[f.vAxis] + 0.5f, 0.0f, 1.0f);
            LightRGB bl = BilerpLight(corners[wf][0], corners[wf][1], corners[wf][2], corners[wf][3], tu, tv);
            if (std::abs(rel[f.axis]) < 0.49f) {
                bl.r = (std::max)(bl.r, selfLight.r);
                bl.g = (std::max)(bl.g, selfLight.g);
                bl.b = (std::max)(bl.b, selfLight.b);
            }
            lr += bl.r;
            lg += bl.g;
            lb += bl.b;
        }

        const float r = static_cast<float>(v.dif.r) * lr;
        const float g = static_cast<float>(v.dif.g) * lg;
        const float b = static_cast<float>(v.dif.b) * lb;
        v.dif.r = static_cast<uint8_t>(std::clamp(static_cast<int>(r + 0.5f), 0, 255));
        v.dif.g = static_cast<uint8_t>(std::clamp(static_cast<int>(g + 0.5f), 0, 255));
        v.dif.b = static_cast<uint8_t>(std::clamp(static_cast<int>(b + 0.5f), 0, 255));
    }
}

void BakeSolidCubeFace(
    std::vector<Vertex3D>& vertices,
    size_t startIndex,
    const VoxelCoord& blockCoord,
    int worldFace,
    const ChunkBuildLightingParams& params) {

    if (!params.bakeLighting || startIndex + 4 > vertices.size()) {
        return;
    }

    const float ambient = 0.06f + 0.94f * std::clamp(params.ambientBrightness, 0.05f, 1.0f);
    const auto& f = kVoxelFaces[worldFace];
    const float base = ComputeDirectionalShade(f.Normal()) * ambient;
    const bool hasGrid = (params.lightGrid != nullptr && params.lightGrid->HasLitCells());

    for (size_t c = 0; c < 4; ++c) {
        Vertex3D& v = vertices[startIndex + c];
        float lr = base;
        float lg = base;
        float lb = base;
        if (hasGrid) {
            const int du = (f.corners[c][f.uAxis] != 0) ? 1 : -1;
            const int dv = (f.corners[c][f.vAxis] != 0) ? 1 : -1;
            const LightRGB bl = SampleSmoothCornerLight(*params.lightGrid, blockCoord, worldFace, du, dv);
            lr += bl.r;
            lg += bl.g;
            lb += bl.b;
        }
        v.dif.r = static_cast<uint8_t>(std::clamp(static_cast<int>(static_cast<float>(v.dif.r) * lr + 0.5f), 0, 255));
        v.dif.g = static_cast<uint8_t>(std::clamp(static_cast<int>(static_cast<float>(v.dif.g) * lg + 0.5f), 0, 255));
        v.dif.b = static_cast<uint8_t>(std::clamp(static_cast<int>(static_cast<float>(v.dif.b) * lb + 0.5f), 0, 255));
    }
}

} // namespace VoxelLightBaker
} // namespace Core3D
