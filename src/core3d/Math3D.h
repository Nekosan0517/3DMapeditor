#pragma once

#ifndef GLM_FORCE_LEFT_HANDED
#define GLM_FORCE_LEFT_HANDED
#endif
#ifndef GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#endif

#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace Core3D {

using Vec2 = glm::vec2;
using Vec3 = glm::vec3;
using Vec4 = glm::vec4;
using Mat4 = glm::mat4;

struct ColorU8 {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;
};

static_assert(sizeof(ColorU8) == 4, "ColorU8 must be 4 bytes for UBYTE4_NORM vertex format");

inline constexpr ColorU8 MakeColorU8(int r, int g, int b, int a = 255) noexcept {
    auto clampU8 = [](int v) constexpr noexcept -> uint8_t {
        return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
    };
    return ColorU8{ clampU8(r), clampU8(g), clampU8(b), clampU8(a) };
}

struct Vertex3D {
    Vec3 pos{ 0.0f, 0.0f, 0.0f };
    Vec3 norm{ 0.0f, 1.0f, 0.0f };
    ColorU8 dif{ 255, 255, 255, 255 };
    float u = 0.0f;
    float v = 0.0f;
};

static_assert(sizeof(Vertex3D) == 36, "Vertex3D must remain tightly packed (36 bytes)");

struct LineVertex3D {
    Vec3 pos{ 0.0f, 0.0f, 0.0f };
    ColorU8 color{ 255, 255, 255, 255 };
};

static_assert(sizeof(LineVertex3D) == 16, "LineVertex3D must remain tightly packed (16 bytes)");

inline Vertex3D MakeMeshVertex(
    const Vec3& pos,
    const Vec3& norm,
    const ColorU8& dif,
    float u = 0.0f,
    float v = 0.0f) noexcept {
    return Vertex3D{ pos, norm, dif, u, v };
}

inline Mat4 Mat4Identity() noexcept {
    return Mat4(1.0f);
}

inline Mat4 Mat4Scale(const Vec3& s) noexcept {
    return glm::scale(Mat4(1.0f), s);
}

inline Mat4 Mat4Scale(float uniformScale) noexcept {
    return glm::scale(Mat4(1.0f), Vec3(uniformScale));
}

inline Mat4 Mat4Translate(const Vec3& t) noexcept {
    return glm::translate(Mat4(1.0f), t);
}

// Left-handed column-vector axis rotations matching VoxelOrientation / DxLib MGetRotX/Y/Z:
//   X +90: (x, y, z) -> (x, -z, y)
//   Y +90: (x, y, z) -> (z, y, -x)
//   Z +90: (x, y, z) -> (-y, x, z)
inline Mat4 Mat4RotateX(float radians) noexcept {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 m(1.0f);
    m[1][1] = c;
    m[1][2] = s;
    m[2][1] = -s;
    m[2][2] = c;
    return m;
}

inline Mat4 Mat4RotateY(float radians) noexcept {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 m(1.0f);
    m[0][0] = c;
    m[0][2] = -s;
    m[2][0] = s;
    m[2][2] = c;
    return m;
}

inline Mat4 Mat4RotateZ(float radians) noexcept {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    Mat4 m(1.0f);
    m[0][0] = c;
    m[0][1] = s;
    m[1][0] = -s;
    m[1][1] = c;
    return m;
}

// Column-vector affine basis matrix: Col0=right, Col1=up, Col2=forward, Col3=translation.
inline Mat4 BuildBasisMatrix(
    const Vec3& right,
    const Vec3& up,
    const Vec3& forward,
    const Vec3& translation) noexcept {
    Mat4 m(1.0f);
    m[0] = Vec4(right, 0.0f);
    m[1] = Vec4(up, 0.0f);
    m[2] = Vec4(forward, 0.0f);
    m[3] = Vec4(translation, 1.0f);
    return m;
}

inline Vec3 TransformPoint(const Mat4& m, const Vec3& p) noexcept {
    const Vec4 r = m * Vec4(p, 1.0f);
    return Vec3(r.x, r.y, r.z);
}

inline Vec3 TransformDirection(const Mat4& m, const Vec3& v) noexcept {
    const Vec4 r = m * Vec4(v, 0.0f);
    return Vec3(r.x, r.y, r.z);
}

inline float VecLengthSq(const Vec3& v) noexcept {
    return glm::dot(v, v);
}

inline float VecLength(const Vec3& v) noexcept {
    return glm::length(v);
}

inline Vec3 SafeNormalize(const Vec3& v, const Vec3& fallback = Vec3(0.0f, 0.0f, 1.0f)) noexcept {
    const float lenSq = VecLengthSq(v);
    if (lenSq > 1e-10f) {
        return v * (1.0f / std::sqrt(lenSq));
    }
    return fallback;
}

struct FrustumPlanes {
    // Each plane (a, b, c, d) satisfies a*x + b*y + c*z + d >= 0 inside frustum.
    Vec4 planes[6]{};

    static FrustumPlanes FromViewProj(const Mat4& vp) noexcept {
        // Gribb-Hartmann extraction for column-vector clip space:
        //   -w <= x <= w, -w <= y <= w, 0 <= z <= w (D3D/ZO)
        const Vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
        const Vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
        const Vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
        const Vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

        FrustumPlanes out{};
        out.planes[0] = row3 + row0; // Left
        out.planes[1] = row3 - row0; // Right
        out.planes[2] = row3 + row1; // Bottom
        out.planes[3] = row3 - row1; // Top
        out.planes[4] = row2;        // Near (z >= 0)
        out.planes[5] = row3 - row2; // Far  (z <= w)
        for (Vec4& p : out.planes) {
            const float len = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            if (len > 1e-6f) {
                p /= len;
            }
        }
        return out;
    }

    bool IntersectsAabb(const Vec3& bMin, const Vec3& bMax) const noexcept {
        for (const Vec4& p : planes) {
            const float px = (p.x >= 0.0f) ? bMax.x : bMin.x;
            const float py = (p.y >= 0.0f) ? bMax.y : bMin.y;
            const float pz = (p.z >= 0.0f) ? bMax.z : bMin.z;
            if (p.x * px + p.y * py + p.z * pz + p.w < 0.0f) {
                return false;
            }
        }
        return true;
    }
};

} // namespace Core3D

