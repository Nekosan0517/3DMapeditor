#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/DxRenderUtil.h"

namespace Core3D {

void DynamicMeshBatch::Clear() {
    m_vertices.clear();
    m_indices.clear();
}

void DynamicMeshBatch::ReleaseMemory() {
    std::vector<VERTEX3D>().swap(m_vertices);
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

void DynamicMeshBatch::AppendTriangle(const VERTEX3D& a, const VERTEX3D& b, const VERTEX3D& c) {
    m_vertices.push_back(a);
    m_vertices.push_back(b);
    m_vertices.push_back(c);
}

void DynamicMeshBatch::AppendTriangle(const Vertex3D& a, const Vertex3D& b, const Vertex3D& c) {
    AppendTriangle(ToDxVertex3D(a), ToDxVertex3D(b), ToDxVertex3D(c));
}

void DynamicMeshBatch::AppendQuad(
    const VECTOR& a, const VECTOR& b, const VECTOR& c, const VECTOR& d,
    const COLOR_U8& dif,
    const VECTOR& norm,
    const COLOR_U8& spc) {

    const VERTEX3D va = MakeVertex3D(a, norm, dif, spc);
    const VERTEX3D vb = MakeVertex3D(b, norm, dif, spc);
    const VERTEX3D vc = MakeVertex3D(c, norm, dif, spc);
    const VERTEX3D vd = MakeVertex3D(d, norm, dif, spc);
    m_vertices.push_back(va);
    m_vertices.push_back(vb);
    m_vertices.push_back(vc);
    m_vertices.push_back(va);
    m_vertices.push_back(vc);
    m_vertices.push_back(vd);
}

void DynamicMeshBatch::AppendQuad(
    const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
    const ColorU8& dif,
    const Vec3& norm) {
    AppendQuad(ToDxVec(a), ToDxVec(b), ToDxVec(c), ToDxVec(d), ToDxColorU8(dif), ToDxVec(norm));
}

void DynamicMeshBatch::AppendIndexedCubeFace(
    const float xs[2], const float ys[2], const float zs[2],
    const VoxelFaceSpec& face,
    const COLOR_U8& dif,
    const COLOR_U8& spc,
    int graphHandle,
    int transFlag) {

    if (m_vertices.size() + 4 > kMaxIndexedVertices) {
        FlushIndexed(graphHandle, transFlag);
    }

    const unsigned short base = static_cast<unsigned short>(m_vertices.size());
    const VECTOR norm = ToDxVec(face.Normal());
    for (size_t c = 0; c < 4; ++c) {
        const VECTOR pos = VGet(xs[face.corners[c][0]], ys[face.corners[c][1]], zs[face.corners[c][2]]);
        m_vertices.push_back(MakeVertex3D(pos, norm, dif, spc, kVoxelQuadCornerU[c], kVoxelQuadCornerV[c]));
    }
    for (unsigned short qi : kVoxelQuadIndices) {
        m_indices.push_back(static_cast<unsigned short>(base + qi));
    }
}

void DynamicMeshBatch::FlushIndexed(int graphHandle, int transFlag) {
    if (!m_vertices.empty() && m_indices.size() >= 3) {
        DrawPolygonIndexed3D(
            m_vertices.data(),
            static_cast<int>(m_vertices.size()),
            m_indices.data(),
            static_cast<int>(m_indices.size() / 3),
            graphHandle,
            transFlag);
    }
    Clear();
}

void DynamicMeshBatch::FlushTriangles(int graphHandle, int transFlag, int alpha) {
    if (m_vertices.size() >= 3) {
        ScopedBlendMode blend(DX_BLENDMODE_ALPHA, alpha, alpha < 255);
        DrawPolygon3D(
            m_vertices.data(),
            static_cast<int>(m_vertices.size() / 3),
            graphHandle,
            transFlag);
    }
    Clear();
}

} // namespace Core3D
