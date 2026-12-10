#pragma once

#include "DxLib.h"
#include <vector>

namespace Core3D {

// RAII owner for a paired DxLib 3D vertex/index GPU buffer (non-copyable, movable).
class GpuMeshBuffer {
public:
    GpuMeshBuffer() = default;
    ~GpuMeshBuffer();
    GpuMeshBuffer(const GpuMeshBuffer&) = delete;
    GpuMeshBuffer& operator=(const GpuMeshBuffer&) = delete;
    GpuMeshBuffer(GpuMeshBuffer&& other) noexcept;
    GpuMeshBuffer& operator=(GpuMeshBuffer&& other) noexcept;

    void Release();
    bool Upload(const std::vector<VERTEX3D>& vertices, const std::vector<unsigned short>& indices);
    bool EnsureUploaded(const std::vector<VERTEX3D>& vertices, const std::vector<unsigned short>& indices);
    bool Draw(int graphHandle = DX_NONE_GRAPH, int transFlag = FALSE) const;

    bool IsValid() const { return m_vertexBuf != -1 && m_indexBuf != -1 && m_triangleCount > 0; }
    int GetVertexBufferHandle() const { return m_vertexBuf; }
    int GetIndexBufferHandle() const { return m_indexBuf; }
    int GetTriangleCount() const { return m_triangleCount; }

private:
    int m_vertexBuf = -1;
    int m_indexBuf = -1;
    int m_triangleCount = 0;
    bool m_uploadAttempted = false;
};

} // namespace Core3D
