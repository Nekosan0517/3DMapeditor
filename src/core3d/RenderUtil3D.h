#pragma once

#include "core3d/Math3D.h"
#include "core3d/RenderQueue3D.h"
#include "core3d/VoxelFaceTable.h"
#include <algorithm>
#include <cstddef>
#include <vector>

namespace Core3D {

class ScopedWorldTransform {
public:
    explicit ScopedWorldTransform(const Mat4& world, bool active = true)
        : m_active(active) {
        if (m_active) {
            m_prev = RenderQueue3D::State().world;
            RenderQueue3D::State().world = world;
        }
    }
    ~ScopedWorldTransform() {
        if (m_active) {
            RenderQueue3D::State().world = m_prev;
        }
    }
    ScopedWorldTransform(const ScopedWorldTransform&) = delete;
    ScopedWorldTransform& operator=(const ScopedWorldTransform&) = delete;

private:
    bool m_active = false;
    Mat4 m_prev = Mat4Identity();
};

class ScopedLighting {
public:
    explicit ScopedLighting(bool enabled) {
        m_prev = RenderQueue3D::State().lighting;
        RenderQueue3D::State().lighting = enabled;
    }
    ~ScopedLighting() { RenderQueue3D::State().lighting = m_prev; }
    ScopedLighting(const ScopedLighting&) = delete;
    ScopedLighting& operator=(const ScopedLighting&) = delete;

private:
    bool m_prev = true;
};

class ScopedZBuffer {
public:
    explicit ScopedZBuffer(bool enabled) {
        m_prev = RenderQueue3D::State().depthTest;
        RenderQueue3D::State().depthTest = enabled;
    }
    ~ScopedZBuffer() { RenderQueue3D::State().depthTest = m_prev; }
    ScopedZBuffer(const ScopedZBuffer&) = delete;
    ScopedZBuffer& operator=(const ScopedZBuffer&) = delete;

private:
    bool m_prev = true;
};

class ScopedZWrite {
public:
    explicit ScopedZWrite(bool enabled) {
        m_prev = RenderQueue3D::State().depthWrite;
        RenderQueue3D::State().depthWrite = enabled;
    }
    ~ScopedZWrite() { RenderQueue3D::State().depthWrite = m_prev; }
    ScopedZWrite(const ScopedZWrite&) = delete;
    ScopedZWrite& operator=(const ScopedZWrite&) = delete;

private:
    bool m_prev = true;
};

class ScopedBackCulling {
public:
    explicit ScopedBackCulling(bool enabled) {
        m_prev = RenderQueue3D::State().backCull;
        RenderQueue3D::State().backCull = enabled;
    }
    ~ScopedBackCulling() { RenderQueue3D::State().backCull = m_prev; }
    ScopedBackCulling(const ScopedBackCulling&) = delete;
    ScopedBackCulling& operator=(const ScopedBackCulling&) = delete;

private:
    bool m_prev = true;
};

class ScopedAlphaBlend {
public:
    explicit ScopedAlphaBlend(int alpha255, bool active = true)
        : m_active(active) {
        if (m_active) {
            m_prev = RenderQueue3D::State().alpha;
            RenderQueue3D::State().alpha = std::clamp(static_cast<float>(alpha255) / 255.0f, 0.0f, 1.0f);
        }
    }
    ~ScopedAlphaBlend() {
        if (m_active) {
            RenderQueue3D::State().alpha = m_prev;
        }
    }
    ScopedAlphaBlend(const ScopedAlphaBlend&) = delete;
    ScopedAlphaBlend& operator=(const ScopedAlphaBlend&) = delete;

private:
    bool m_active = false;
    float m_prev = 1.0f;
};

// Persistent reusable CPU vertex/index batch for dynamic immediate-mode 3D overlays (gizmos, previews, grids).
class DynamicMeshBatch {
public:
    static constexpr size_t kMaxIndexedVertices = 60000;

    void Clear();
    void ReleaseMemory();
    void Reserve(size_t vertexCount, size_t indexCount = 0);

    void AppendTriangle(const Vertex3D& a, const Vertex3D& b, const Vertex3D& c);
    void AppendQuad(
        const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
        const ColorU8& dif,
        const Vec3& norm = Vec3(0.0f, 1.0f, 0.0f));

    void AppendIndexedCubeFace(
        const float xs[2], const float ys[2], const float zs[2],
        const VoxelFaceSpec& face,
        const ColorU8& dif,
        bool useWireframeTex);

    void FlushIndexed(bool useWireframeTex = false);
    void FlushTriangles(bool useWireframeTex = false, int alpha = 255);

private:
    std::vector<Vertex3D> m_vertices;
    std::vector<unsigned short> m_indices;
};

} // namespace Core3D

