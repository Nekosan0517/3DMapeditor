#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/GpuMeshBuffer.h"

namespace Core3D {

GpuMeshBuffer::~GpuMeshBuffer() {
    Release();
}

GpuMeshBuffer::GpuMeshBuffer(GpuMeshBuffer&& other) noexcept
    : m_vertexBuf(other.m_vertexBuf),
      m_indexBuf(other.m_indexBuf),
      m_triangleCount(other.m_triangleCount),
      m_uploadAttempted(other.m_uploadAttempted) {
    other.m_vertexBuf = -1;
    other.m_indexBuf = -1;
    other.m_triangleCount = 0;
    other.m_uploadAttempted = false;
}

GpuMeshBuffer& GpuMeshBuffer::operator=(GpuMeshBuffer&& other) noexcept {
    if (this != &other) {
        Release();
        m_vertexBuf = other.m_vertexBuf;
        m_indexBuf = other.m_indexBuf;
        m_triangleCount = other.m_triangleCount;
        m_uploadAttempted = other.m_uploadAttempted;
        other.m_vertexBuf = -1;
        other.m_indexBuf = -1;
        other.m_triangleCount = 0;
        other.m_uploadAttempted = false;
    }
    return *this;
}

void GpuMeshBuffer::Release() {
    if (DxLib_IsInit() == TRUE) {
        if (m_vertexBuf != -1) {
            DeleteVertexBuffer(m_vertexBuf);
        }
        if (m_indexBuf != -1) {
            DeleteIndexBuffer(m_indexBuf);
        }
    }
    m_vertexBuf = -1;
    m_indexBuf = -1;
    m_triangleCount = 0;
    m_uploadAttempted = false;
}

bool GpuMeshBuffer::Upload(
    const std::vector<VERTEX3D>& vertices,
    const std::vector<unsigned short>& indices) {

    Release();
    if (vertices.empty() || indices.size() < 3) {
        return false;
    }

    m_uploadAttempted = true;
    const int vNum = static_cast<int>(vertices.size());
    const int iNum = static_cast<int>(indices.size());
    m_vertexBuf = CreateVertexBuffer(vNum, DX_VERTEX_TYPE_NORMAL_3D);
    m_indexBuf = CreateIndexBuffer(iNum, DX_INDEX_TYPE_16BIT);
    if (m_vertexBuf == -1 || m_indexBuf == -1) {
        Release();
        m_uploadAttempted = true;
        return false;
    }

    SetVertexBufferData(0, vertices.data(), vNum, m_vertexBuf);
    SetIndexBufferData(0, indices.data(), iNum, m_indexBuf);
    m_triangleCount = iNum / 3;
    return true;
}

bool GpuMeshBuffer::EnsureUploaded(
    const std::vector<VERTEX3D>& vertices,
    const std::vector<unsigned short>& indices) {

    if (IsValid()) {
        return true;
    }
    if (m_uploadAttempted || vertices.empty() || indices.size() < 3) {
        return false;
    }
    return Upload(vertices, indices);
}

bool GpuMeshBuffer::Draw(int graphHandle, int transFlag) const {
    if (!IsValid()) {
        return false;
    }
    DrawPolygonIndexed3D_UseVertexBuffer(m_vertexBuf, m_indexBuf, graphHandle, transFlag);
    return true;
}

} // namespace Core3D
