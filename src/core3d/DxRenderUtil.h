#pragma once

#include "DxLib.h"
#include "core3d/Math3D.h"
#include "core3d/VoxelFaceTable.h"
#include <cstddef>
#include <vector>

namespace Core3D {

// Temporary DxLib <-> Math3D (GLM) conversion helpers (removed in Phase 4 when DxLib is dropped).
inline VECTOR ToDxVec(const Vec3& v) noexcept { return VGet(v.x, v.y, v.z); }
inline Vec3 FromDxVec(const VECTOR& v) noexcept { return Vec3(v.x, v.y, v.z); }

inline COLOR_U8 ToDxColorU8(const ColorU8& c) noexcept {
    return GetColorU8(c.r, c.g, c.b, c.a);
}

inline MATRIX ToDxMat(const Mat4& m) noexcept {
    MATRIX out{};
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            out.m[c][r] = m[c][r];
        }
    }
    return out;
}

inline Mat4 FromDxMat(const MATRIX& m) noexcept {
    Mat4 out(1.0f);
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            out[c][r] = m.m[c][r];
        }
    }
    return out;
}

inline VERTEX3D ToDxVertex3D(const Vertex3D& v) noexcept {
    VERTEX3D out{};
    out.pos = ToDxVec(v.pos);
    out.norm = ToDxVec(v.norm);
    out.dif = ToDxColorU8(v.dif);
    out.spc = GetColorU8(0, 0, 0, 255);
    out.u = v.u;
    out.v = v.v;
    return out;
}

inline VERTEX3D MakeVertex3D(
    const VECTOR& pos,
    const VECTOR& norm,
    const COLOR_U8& dif,
    const COLOR_U8& spc = GetColorU8(0, 0, 0, 255),
    float u = 0.0f,
    float v = 0.0f) {
    VERTEX3D vert{};
    vert.pos = pos;
    vert.norm = norm;
    vert.dif = dif;
    vert.spc = spc;
    vert.u = u;
    vert.v = v;
    return vert;
}

class ScopedWorldTransform {
public:
    explicit ScopedWorldTransform(const MATRIX& world, bool active = true)
        : m_active(active) {
        if (m_active) {
            SetTransformToWorld(&world);
        }
    }
    explicit ScopedWorldTransform(const Mat4& world, bool active = true)
        : m_active(active) {
        if (m_active) {
            const MATRIX dxWorld = ToDxMat(world);
            SetTransformToWorld(&dxWorld);
        }
    }
    ~ScopedWorldTransform() {
        if (m_active) {
            MATRIX ident = MGetIdent();
            SetTransformToWorld(&ident);
        }
    }
    ScopedWorldTransform(const ScopedWorldTransform&) = delete;
    ScopedWorldTransform& operator=(const ScopedWorldTransform&) = delete;

private:
    bool m_active = false;
};

class ScopedLighting {
public:
    explicit ScopedLighting(bool enabled, bool restoreValue = true)
        : m_restoreValue(restoreValue) {
        SetUseLighting(enabled ? TRUE : FALSE);
    }
    ~ScopedLighting() { SetUseLighting(m_restoreValue ? TRUE : FALSE); }
    ScopedLighting(const ScopedLighting&) = delete;
    ScopedLighting& operator=(const ScopedLighting&) = delete;

private:
    bool m_restoreValue = true;
};

class ScopedZBuffer {
public:
    explicit ScopedZBuffer(bool enabled, bool restoreValue = true)
        : m_restoreValue(restoreValue) {
        SetUseZBuffer3D(enabled ? TRUE : FALSE);
    }
    ~ScopedZBuffer() { SetUseZBuffer3D(m_restoreValue ? TRUE : FALSE); }
    ScopedZBuffer(const ScopedZBuffer&) = delete;
    ScopedZBuffer& operator=(const ScopedZBuffer&) = delete;

private:
    bool m_restoreValue = true;
};

class ScopedZWrite {
public:
    explicit ScopedZWrite(bool enabled, bool restoreValue = true)
        : m_restoreValue(restoreValue) {
        SetWriteZBuffer3D(enabled ? TRUE : FALSE);
    }
    ~ScopedZWrite() { SetWriteZBuffer3D(m_restoreValue ? TRUE : FALSE); }
    ScopedZWrite(const ScopedZWrite&) = delete;
    ScopedZWrite& operator=(const ScopedZWrite&) = delete;

private:
    bool m_restoreValue = true;
};

class ScopedBackCulling {
public:
    explicit ScopedBackCulling(bool enabled, bool restoreValue = true)
        : m_restoreValue(restoreValue) {
        SetUseBackCulling(enabled ? TRUE : FALSE);
    }
    ~ScopedBackCulling() { SetUseBackCulling(m_restoreValue ? TRUE : FALSE); }
    ScopedBackCulling(const ScopedBackCulling&) = delete;
    ScopedBackCulling& operator=(const ScopedBackCulling&) = delete;

private:
    bool m_restoreValue = true;
};

class ScopedBlendMode {
public:
    ScopedBlendMode(int mode, int param, bool active = true)
        : m_active(active) {
        if (m_active) {
            SetDrawBlendMode(mode, param);
        }
    }
    ~ScopedBlendMode() {
        if (m_active) {
            SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        }
    }
    ScopedBlendMode(const ScopedBlendMode&) = delete;
    ScopedBlendMode& operator=(const ScopedBlendMode&) = delete;

private:
    bool m_active = false;
};

class ScopedDrawMode {
public:
    ScopedDrawMode(int mode, bool active = true)
        : m_active(active) {
        if (m_active) {
            m_prevMode = GetDrawMode();
            SetDrawMode(mode);
        }
    }
    ~ScopedDrawMode() {
        if (m_active) {
            SetDrawMode(m_prevMode);
        }
    }
    ScopedDrawMode(const ScopedDrawMode&) = delete;
    ScopedDrawMode& operator=(const ScopedDrawMode&) = delete;

private:
    bool m_active = false;
    int m_prevMode = DX_DRAWMODE_NEAREST;
};

// Persistent reusable CPU vertex/index batch for dynamic immediate-mode 3D overlays (gizmos, previews, grids).
class DynamicMeshBatch {
public:
    static constexpr size_t kMaxIndexedVertices = 60000;

    void Clear();
    void ReleaseMemory();
    void Reserve(size_t vertexCount, size_t indexCount = 0);

    void AppendTriangle(const VERTEX3D& a, const VERTEX3D& b, const VERTEX3D& c);
    void AppendTriangle(const Vertex3D& a, const Vertex3D& b, const Vertex3D& c);
    void AppendQuad(
        const VECTOR& a, const VECTOR& b, const VECTOR& c, const VECTOR& d,
        const COLOR_U8& dif,
        const VECTOR& norm = VGet(0.0f, 1.0f, 0.0f),
        const COLOR_U8& spc = GetColorU8(0, 0, 0, 255));
    void AppendQuad(
        const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
        const ColorU8& dif,
        const Vec3& norm = Vec3(0.0f, 1.0f, 0.0f));

    void AppendIndexedCubeFace(
        const float xs[2], const float ys[2], const float zs[2],
        const VoxelFaceSpec& face,
        const COLOR_U8& dif,
        const COLOR_U8& spc,
        int graphHandle,
        int transFlag);

    void FlushIndexed(int graphHandle = DX_NONE_GRAPH, int transFlag = TRUE);
    void FlushTriangles(int graphHandle = DX_NONE_GRAPH, int transFlag = TRUE, int alpha = 255);

private:
    std::vector<VERTEX3D> m_vertices;
    std::vector<unsigned short> m_indices;
};

} // namespace Core3D
