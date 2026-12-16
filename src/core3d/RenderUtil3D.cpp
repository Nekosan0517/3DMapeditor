#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/RenderUtil3D.h"

namespace Core3D {

void DynamicMeshBatch::Clear() {
    m_vertices.clear();
    m_indices.clear();
}

void DynamicMeshBatch::ReleaseMemory() {
    std::vector<Vertex3D>().swap(m_vertices);
    std::vector<unsigned short>().swap(m_indices);
}

void DynamicMeshBatch::Reserve(size_t vertexCount, size_t indexCount) {
    if (vertexCount > m_vertices.capacity()) {
        m_vertices.reserve(vertexCount);
    }
    if (indexCount > m_indices.capacity()) {
        m_indices.reserve(indexCount);
    }
}

void DynamicMeshBatch::AppendTriangle(const Vertex3D& a, const Vertex3D& b, const Vertex3D& c) {
    m_vertices.push_back(a);
    m_vertices.push_back(b);
    m_vertices.push_back(c);
}

void DynamicMeshBatch::AppendQuad(
    const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
    const ColorU8& dif,
    const Vec3& norm) {

    const Vertex3D va = MakeMeshVertex(a, norm, dif);
    const Vertex3D vb = MakeMeshVertex(b, norm, dif);
    const Vertex3D vc = MakeMeshVertex(c, norm, dif);
    const Vertex3D vd = MakeMeshVertex(d, norm, dif);
    m_vertices.push_back(va);
    m_vertices.push_back(vb);
    m_vertices.push_back(vc);
    m_vertices.push_back(va);
    m_vertices.push_back(vc);
    m_vertices.push_back(vd);
}

void DynamicMeshBatch::AppendIndexedCubeFace(
    const float xs[2], const float ys[2], const float zs[2],
    const VoxelFaceSpec& face,
    const ColorU8& dif,
    bool useWireframeTex) {

    if (m_vertices.size() + 4 > kMaxIndexedVertices) {
        FlushIndexed(useWireframeTex);
    }

    const unsigned short base = static_cast<unsigned short>(m_vertices.size());
    const Vec3 norm = face.Normal();
    for (size_t c = 0; c < 4; ++c) {
        const Vec3 pos(xs[face.corners[c][0]], ys[face.corners[c][1]], zs[face.corners[c][2]]);
        m_vertices.push_back(MakeMeshVertex(pos, norm, dif, kVoxelQuadCornerU[c], kVoxelQuadCornerV[c]));
    }
    for (unsigned short qi : kVoxelQuadIndices) {
        m_indices.push_back(static_cast<unsigned short>(base + qi));
    }
}

void DynamicMeshBatch::FlushIndexed(bool useWireframeTex) {
    if (!m_vertices.empty() && m_indices.size() >= 3) {
        RenderQueue3D::DrawDynamicIndexed(m_vertices, m_indices, useWireframeTex);
    }
    Clear();
}

void DynamicMeshBatch::FlushTriangles(bool useWireframeTex, int alpha) {
    if (m_vertices.size() >= 3) {
        const float alphaF = std::clamp(static_cast<float>(alpha) / 255.0f, 0.0f, 1.0f);
        RenderQueue3D::DrawDynamicTriangles(m_vertices, useWireframeTex, alphaF);
    }
    Clear();
}

} // namespace Core3D

