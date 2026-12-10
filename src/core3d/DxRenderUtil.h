#pragma once

#include "DxLib.h"
#include "core3d/VoxelFaceTable.h"
#include <cstddef>
#include <vector>

namespace Core3D {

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
    void AppendQuad(
        const VECTOR& a, const VECTOR& b, const VECTOR& c, const VECTOR& d,
        const COLOR_U8& dif,
        const VECTOR& norm = VGet(0.0f, 1.0f, 0.0f),
        const COLOR_U8& spc = GetColorU8(0, 0, 0, 255));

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
