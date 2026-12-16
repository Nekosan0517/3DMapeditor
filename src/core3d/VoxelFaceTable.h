#pragma once

#include "core3d/Math3D.h"
#include <array>
#include <cstdint>

namespace Core3D {

// Canonical 6-face cube specification (-Z, +Z, -X, +X, +Y, -Y) matching VoxelOrientation face bit order.
struct VoxelFaceSpec {
    int dx, dy, dz;
    int axis;   // 0=X, 1=Y, 2=Z
    int uAxis;
    int vAxis;
    float nx, ny, nz;
    std::array<std::array<int, 3>, 4> corners; // 0 -> min, 1 -> max (DxLib LH clockwise from outside)

    Vec3 Normal() const noexcept { return Vec3(nx, ny, nz); }
};

inline constexpr std::array<VoxelFaceSpec, 6> kVoxelFaces = {{
    // 0: -Z
    {  0,  0, -1, 2, 0, 1,  0.0f,  0.0f, -1.0f, {{ {0,0,0}, {0,1,0}, {1,1,0}, {1,0,0} }} },
    // 1: +Z
    {  0,  0,  1, 2, 0, 1,  0.0f,  0.0f,  1.0f, {{ {1,0,1}, {1,1,1}, {0,1,1}, {0,0,1} }} },
    // 2: -X
    { -1,  0,  0, 0, 2, 1, -1.0f,  0.0f,  0.0f, {{ {0,0,1}, {0,1,1}, {0,1,0}, {0,0,0} }} },
    // 3: +X
    {  1,  0,  0, 0, 2, 1,  1.0f,  0.0f,  0.0f, {{ {1,0,0}, {1,1,0}, {1,1,1}, {1,0,1} }} },
    // 4: +Y
    {  0,  1,  0, 1, 0, 2,  0.0f,  1.0f,  0.0f, {{ {0,1,0}, {0,1,1}, {1,1,1}, {1,1,0} }} },
    // 5: -Y
    {  0, -1,  0, 1, 0, 2,  0.0f, -1.0f,  0.0f, {{ {0,0,1}, {0,0,0}, {1,0,0}, {1,0,1} }} },
}};

inline constexpr std::array<float, 4> kVoxelQuadCornerU = { 0.0f, 0.0f, 1.0f, 1.0f };
inline constexpr std::array<float, 4> kVoxelQuadCornerV = { 1.0f, 0.0f, 0.0f, 1.0f };
inline constexpr std::array<unsigned short, 6> kVoxelQuadIndices = { 0, 1, 2, 0, 2, 3 };
inline constexpr uint8_t kAllVoxelFacesMask = 0x3Fu;

} // namespace Core3D
