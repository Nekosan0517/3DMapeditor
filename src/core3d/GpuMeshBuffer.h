#pragma once

#include "core3d/Math3D.h"
#include <SDL3/SDL_gpu.h>
#include <cstdint>
#include <vector>

namespace Core3D {

// RAII owner for a paired SDL_GPU 3D vertex/index GPU buffer (non-copyable, movable).
class GpuMeshBuffer {
public:
    GpuMeshBuffer() = default;
    ~GpuMeshBuffer();
    GpuMeshBuffer(const GpuMeshBuffer&) = delete;
    GpuMeshBuffer& operator=(const GpuMeshBuffer&) = delete;
    GpuMeshBuffer(GpuMeshBuffer&& other) noexcept;
    GpuMeshBuffer& operator=(GpuMeshBuffer&& other) noexcept;

    void Release();
    bool Upload(const std::vector<Vertex3D>& vertices, const std::vector<unsigned short>& indices);
    bool EnsureUploaded(const std::vector<Vertex3D>& vertices, const std::vector<unsigned short>& indices);
    bool Draw(bool useWireframeTex = false) const;

    bool IsValid() const { return m_vertexBuf != nullptr && m_indexBuf != nullptr && m_indexCount >= 3; }
    int GetTriangleCount() const { return static_cast<int>(m_indexCount / 3); }

private:
    SDL_GPUBuffer* m_vertexBuf = nullptr;
    SDL_GPUBuffer* m_indexBuf = nullptr;
    uint32_t m_indexCount = 0;
    bool m_uploadAttempted = false;
};

} // namespace Core3D
