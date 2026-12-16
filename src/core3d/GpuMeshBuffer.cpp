#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/GpuMeshBuffer.h"

#include "core3d/GpuDevice.h"
#include "core3d/RenderQueue3D.h"

namespace Core3D {

GpuMeshBuffer::~GpuMeshBuffer() {
    Release();
}

GpuMeshBuffer::GpuMeshBuffer(GpuMeshBuffer&& other) noexcept
    : m_vertexBuf(other.m_vertexBuf),
      m_indexBuf(other.m_indexBuf),
      m_indexCount(other.m_indexCount),
      m_uploadAttempted(other.m_uploadAttempted) {
    other.m_vertexBuf = nullptr;
    other.m_indexBuf = nullptr;
    other.m_indexCount = 0;
    other.m_uploadAttempted = false;
}

GpuMeshBuffer& GpuMeshBuffer::operator=(GpuMeshBuffer&& other) noexcept {
    if (this != &other) {
        Release();
        m_vertexBuf = other.m_vertexBuf;
        m_indexBuf = other.m_indexBuf;
        m_indexCount = other.m_indexCount;
        m_uploadAttempted = other.m_uploadAttempted;
        other.m_vertexBuf = nullptr;
        other.m_indexBuf = nullptr;
        other.m_indexCount = 0;
        other.m_uploadAttempted = false;
    }
    return *this;
}

void GpuMeshBuffer::Release() {
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (dev) {
        if (m_vertexBuf) {
            SDL_ReleaseGPUBuffer(dev, m_vertexBuf);
        }
        if (m_indexBuf) {
            SDL_ReleaseGPUBuffer(dev, m_indexBuf);
        }
    }
    m_vertexBuf = nullptr;
    m_indexBuf = nullptr;
    m_indexCount = 0;
    m_uploadAttempted = false;
}

bool GpuMeshBuffer::Upload(
    const std::vector<Vertex3D>& vertices,
    const std::vector<unsigned short>& indices) {

    Release();
    if (vertices.empty() || indices.size() < 3 || !GpuDevice::IsInitialized()) {
        return false;
    }

    m_uploadAttempted = true;
    const uint32_t vbBytes = static_cast<uint32_t>(vertices.size() * sizeof(Vertex3D));
    const uint32_t ibBytes = static_cast<uint32_t>(indices.size() * sizeof(unsigned short));

    m_vertexBuf = GpuDevice::CreateAndUploadBuffer(vertices.data(), vbBytes, SDL_GPU_BUFFERUSAGE_VERTEX);
    m_indexBuf = GpuDevice::CreateAndUploadBuffer(indices.data(), ibBytes, SDL_GPU_BUFFERUSAGE_INDEX);
    if (!m_vertexBuf || !m_indexBuf) {
        Release();
        m_uploadAttempted = true;
        return false;
    }

    m_indexCount = static_cast<uint32_t>(indices.size());
    return true;
}

bool GpuMeshBuffer::EnsureUploaded(
    const std::vector<Vertex3D>& vertices,
    const std::vector<unsigned short>& indices) {

    if (IsValid()) {
        return true;
    }
    if (m_uploadAttempted || vertices.empty() || indices.size() < 3) {
        return false;
    }
    return Upload(vertices, indices);
}

bool GpuMeshBuffer::Draw(bool useWireframeTex) const {
    if (!IsValid()) {
        return false;
    }
    RenderQueue3D::DrawStaticIndexed(m_vertexBuf, m_indexBuf, m_indexCount, useWireframeTex);
    return true;
}

} // namespace Core3D
