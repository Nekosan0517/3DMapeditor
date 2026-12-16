#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/RenderQueue3D.h"

#include "core3d/GpuDevice.h"
#include "core3d/VoxelFaceTable.h"
#include <algorithm>
#include <cstring>

namespace Core3D {

Mat4 RenderQueue3D::s_viewProj = Mat4Identity();
float RenderQueue3D::s_ambientBrightness = 1.0f;
RenderState3D RenderQueue3D::s_state{};
std::vector<RenderQueue3D::DrawCommand> RenderQueue3D::s_commands;
std::vector<Vertex3D> RenderQueue3D::s_dynMeshVerts;
std::vector<uint32_t> RenderQueue3D::s_dynMeshIndices;
std::vector<LineVertex3D> RenderQueue3D::s_dynLineVerts;

SDL_GPUBuffer* RenderQueue3D::s_dynMeshVB = nullptr;
uint32_t RenderQueue3D::s_dynMeshVBCap = 0;
SDL_GPUBuffer* RenderQueue3D::s_dynMeshIB = nullptr;
uint32_t RenderQueue3D::s_dynMeshIBCap = 0;
SDL_GPUBuffer* RenderQueue3D::s_dynLineVB = nullptr;
uint32_t RenderQueue3D::s_dynLineVBCap = 0;
SDL_GPUTransferBuffer* RenderQueue3D::s_transferBuf = nullptr;
uint32_t RenderQueue3D::s_transferCap = 0;

void RenderQueue3D::BeginScene(const Camera3D& camera, float ambientBrightness) {
    s_viewProj = camera.GetViewProjMatrix();
    s_ambientBrightness = ambientBrightness;
    s_state = RenderState3D{};
}

void RenderQueue3D::EndScene() {
    s_state = RenderState3D{};
}

void RenderQueue3D::ClearFrame() {
    s_commands.clear();
    s_dynMeshVerts.clear();
    s_dynMeshIndices.clear();
    s_dynLineVerts.clear();
    s_state = RenderState3D{};
}

void RenderQueue3D::Shutdown() {
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (dev) {
        if (s_dynMeshVB) SDL_ReleaseGPUBuffer(dev, s_dynMeshVB);
        if (s_dynMeshIB) SDL_ReleaseGPUBuffer(dev, s_dynMeshIB);
        if (s_dynLineVB) SDL_ReleaseGPUBuffer(dev, s_dynLineVB);
        if (s_transferBuf) SDL_ReleaseGPUTransferBuffer(dev, s_transferBuf);
    }
    s_dynMeshVB = nullptr;
    s_dynMeshVBCap = 0;
    s_dynMeshIB = nullptr;
    s_dynMeshIBCap = 0;
    s_dynLineVB = nullptr;
    s_dynLineVBCap = 0;
    s_transferBuf = nullptr;
    s_transferCap = 0;

    std::vector<DrawCommand>().swap(s_commands);
    std::vector<Vertex3D>().swap(s_dynMeshVerts);
    std::vector<uint32_t>().swap(s_dynMeshIndices);
    std::vector<LineVertex3D>().swap(s_dynLineVerts);
}

RenderState3D& RenderQueue3D::State() {
    return s_state;
}

void RenderQueue3D::DrawStaticIndexed(
    SDL_GPUBuffer* vertexBuffer,
    SDL_GPUBuffer* indexBuffer,
    uint32_t indexCount,
    bool useWireframeTex) {

    if (!vertexBuffer || !indexBuffer || indexCount < 3) {
        return;
    }
    DrawCommand cmd{};
    cmd.kind = CmdKind::StaticIndexed;
    cmd.world = s_state.world;
    cmd.lighting = s_state.lighting;
    cmd.useWireframeTex = useWireframeTex;
    cmd.alpha = s_state.alpha;
    cmd.pipeKey = { false, s_state.depthTest, s_state.depthWrite, s_state.backCull, s_state.alpha < 0.999f };
    cmd.staticVB = vertexBuffer;
    cmd.staticIB = indexBuffer;
    cmd.count = indexCount;
    s_commands.push_back(cmd);
}

void RenderQueue3D::DrawDynamicIndexed(
    const std::vector<Vertex3D>& vertices,
    const std::vector<unsigned short>& indices,
    bool useWireframeTex,
    float alphaOverride) {

    if (vertices.empty() || indices.size() < 3) {
        return;
    }
    const float alpha = (alphaOverride >= 0.0f) ? alphaOverride : s_state.alpha;
    const uint32_t baseVert = static_cast<uint32_t>(s_dynMeshVerts.size());
    const uint32_t baseIdx = static_cast<uint32_t>(s_dynMeshIndices.size());

    s_dynMeshVerts.insert(s_dynMeshVerts.end(), vertices.begin(), vertices.end());
    s_dynMeshIndices.reserve(s_dynMeshIndices.size() + indices.size());
    for (unsigned short idx : indices) {
        s_dynMeshIndices.push_back(baseVert + static_cast<uint32_t>(idx));
    }

    DrawCommand cmd{};
    cmd.kind = CmdKind::DynamicIndexed;
    cmd.world = s_state.world;
    cmd.lighting = s_state.lighting;
    cmd.useWireframeTex = useWireframeTex;
    cmd.alpha = alpha;
    cmd.pipeKey = { false, s_state.depthTest, s_state.depthWrite, s_state.backCull, alpha < 0.999f };
    cmd.firstIndex = baseIdx;
    cmd.count = static_cast<uint32_t>(indices.size());
    s_commands.push_back(cmd);
}

void RenderQueue3D::DrawDynamicTriangles(
    const std::vector<Vertex3D>& vertices,
    bool useWireframeTex,
    float alphaOverride) {

    if (vertices.size() < 3) {
        return;
    }
    const float alpha = (alphaOverride >= 0.0f) ? alphaOverride : s_state.alpha;
    const uint32_t baseVert = static_cast<uint32_t>(s_dynMeshVerts.size());
    s_dynMeshVerts.insert(s_dynMeshVerts.end(), vertices.begin(), vertices.end());

    DrawCommand cmd{};
    cmd.kind = CmdKind::DynamicTriangles;
    cmd.world = s_state.world;
    cmd.lighting = s_state.lighting;
    cmd.useWireframeTex = useWireframeTex;
    cmd.alpha = alpha;
    cmd.pipeKey = { false, s_state.depthTest, s_state.depthWrite, s_state.backCull, alpha < 0.999f };
    cmd.firstVertex = baseVert;
    cmd.count = static_cast<uint32_t>(vertices.size());
    s_commands.push_back(cmd);
}

void RenderQueue3D::AddLine(const Vec3& a, const Vec3& b, const ColorU8& color) {
    const Vec3 wa = TransformPoint(s_state.world, a);
    const Vec3 wb = TransformPoint(s_state.world, b);
    const uint32_t baseVert = static_cast<uint32_t>(s_dynLineVerts.size());
    s_dynLineVerts.push_back(LineVertex3D{ wa, color });
    s_dynLineVerts.push_back(LineVertex3D{ wb, color });

    const PipelineKey key{ true, s_state.depthTest, s_state.depthWrite, false, s_state.alpha < 0.999f };
    if (!s_commands.empty()) {
        DrawCommand& prev = s_commands.back();
        if (prev.kind == CmdKind::DynamicLines &&
            prev.pipeKey.Pack() == key.Pack() &&
            prev.alpha == s_state.alpha &&
            prev.firstVertex + prev.count == baseVert) {
            prev.count += 2;
            return;
        }
    }

    DrawCommand cmd{};
    cmd.kind = CmdKind::DynamicLines;
    cmd.pipeKey = key;
    cmd.alpha = s_state.alpha;
    cmd.firstVertex = baseVert;
    cmd.count = 2;
    s_commands.push_back(cmd);
}

void RenderQueue3D::AddWireBox(const Vec3& bMin, const Vec3& bMax, const ColorU8& color) {
    const Vec3 c000(bMin.x, bMin.y, bMin.z);
    const Vec3 c100(bMax.x, bMin.y, bMin.z);
    const Vec3 c110(bMax.x, bMax.y, bMin.z);
    const Vec3 c010(bMin.x, bMax.y, bMin.z);
    const Vec3 c001(bMin.x, bMin.y, bMax.z);
    const Vec3 c101(bMax.x, bMin.y, bMax.z);
    const Vec3 c111(bMax.x, bMax.y, bMax.z);
    const Vec3 c011(bMin.x, bMax.y, bMax.z);

    AddLine(c000, c100, color); AddLine(c100, c110, color);
    AddLine(c110, c010, color); AddLine(c010, c000, color);
    AddLine(c001, c101, color); AddLine(c101, c111, color);
    AddLine(c111, c011, color); AddLine(c011, c001, color);
    AddLine(c000, c001, color); AddLine(c100, c101, color);
    AddLine(c110, c111, color); AddLine(c010, c011, color);
}

void RenderQueue3D::AddSolidBox(const Vec3& bMin, const Vec3& bMax, const ColorU8& color, float alpha) {
    const float xs[2] = { bMin.x, bMax.x };
    const float ys[2] = { bMin.y, bMax.y };
    const float zs[2] = { bMin.z, bMax.z };
    std::vector<Vertex3D> verts;
    std::vector<unsigned short> idxs;
    verts.reserve(24);
    idxs.reserve(36);
    for (const auto& face : kVoxelFaces) {
        const unsigned short base = static_cast<unsigned short>(verts.size());
        const Vec3 norm = face.Normal();
        for (size_t c = 0; c < 4; ++c) {
            const Vec3 pos(xs[face.corners[c][0]], ys[face.corners[c][1]], zs[face.corners[c][2]]);
            verts.push_back(MakeMeshVertex(pos, norm, color, kVoxelQuadCornerU[c], kVoxelQuadCornerV[c]));
        }
        for (unsigned short qi : kVoxelQuadIndices) {
            idxs.push_back(static_cast<unsigned short>(base + qi));
        }
    }
    DrawDynamicIndexed(verts, idxs, false, alpha);
}

bool RenderQueue3D::EnsureDynamicBuffer(
    SDL_GPUBuffer*& buf, uint32_t& capacityBytes, uint32_t requiredBytes, SDL_GPUBufferUsageFlags usage) {

    if (requiredBytes == 0) return true;
    if (buf && capacityBytes >= requiredBytes) return true;
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (!dev) return false;

    if (buf) {
        SDL_ReleaseGPUBuffer(dev, buf);
        buf = nullptr;
        capacityBytes = 0;
    }
    const uint32_t allocBytes = (std::max)(requiredBytes, (std::max)(capacityBytes * 2u, 4096u));
    SDL_GPUBufferCreateInfo info{};
    info.usage = usage;
    info.size = allocBytes;
    buf = SDL_CreateGPUBuffer(dev, &info);
    if (!buf) return false;
    capacityBytes = allocBytes;
    return true;
}

bool RenderQueue3D::EnsureTransferBuffer(uint32_t requiredBytes) {
    if (requiredBytes == 0) return true;
    if (s_transferBuf && s_transferCap >= requiredBytes) return true;
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (!dev) return false;

    if (s_transferBuf) {
        SDL_ReleaseGPUTransferBuffer(dev, s_transferBuf);
        s_transferBuf = nullptr;
        s_transferCap = 0;
    }
    const uint32_t allocBytes = (std::max)(requiredBytes, (std::max)(s_transferCap * 2u, 65536u));
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = allocBytes;
    s_transferBuf = SDL_CreateGPUTransferBuffer(dev, &info);
    if (!s_transferBuf) return false;
    s_transferCap = allocBytes;
    return true;
}

void RenderQueue3D::UploadFrameData(SDL_GPUCommandBuffer* cmdBuf) {
    SDL_GPUDevice* dev = GpuDevice::GetDevice();
    if (!dev || !cmdBuf) return;

    const uint32_t meshVbBytes = static_cast<uint32_t>(s_dynMeshVerts.size() * sizeof(Vertex3D));
    const uint32_t meshIbBytes = static_cast<uint32_t>(s_dynMeshIndices.size() * sizeof(uint32_t));
    const uint32_t lineVbBytes = static_cast<uint32_t>(s_dynLineVerts.size() * sizeof(LineVertex3D));
    const uint32_t totalBytes = meshVbBytes + meshIbBytes + lineVbBytes;
    if (totalBytes == 0) return;

    if (!EnsureDynamicBuffer(s_dynMeshVB, s_dynMeshVBCap, meshVbBytes, SDL_GPU_BUFFERUSAGE_VERTEX) ||
        !EnsureDynamicBuffer(s_dynMeshIB, s_dynMeshIBCap, meshIbBytes, SDL_GPU_BUFFERUSAGE_INDEX) ||
        !EnsureDynamicBuffer(s_dynLineVB, s_dynLineVBCap, lineVbBytes, SDL_GPU_BUFFERUSAGE_VERTEX) ||
        !EnsureTransferBuffer(totalBytes)) {
        return;
    }

    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(dev, s_transferBuf, true));
    if (!mapped) return;

    uint32_t offset = 0;
    const uint32_t meshVbOff = offset;
    if (meshVbBytes > 0) { std::memcpy(mapped + offset, s_dynMeshVerts.data(), meshVbBytes); offset += meshVbBytes; }
    const uint32_t meshIbOff = offset;
    if (meshIbBytes > 0) { std::memcpy(mapped + offset, s_dynMeshIndices.data(), meshIbBytes); offset += meshIbBytes; }
    const uint32_t lineVbOff = offset;
    if (lineVbBytes > 0) { std::memcpy(mapped + offset, s_dynLineVerts.data(), lineVbBytes); offset += lineVbBytes; }
    SDL_UnmapGPUTransferBuffer(dev, s_transferBuf);

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmdBuf);
    auto uploadSlice = [&](SDL_GPUBuffer* dstBuf, uint32_t srcOff, uint32_t bytes) {
        if (bytes == 0 || !dstBuf) return;
        SDL_GPUTransferBufferLocation src{ s_transferBuf, srcOff };
        SDL_GPUBufferRegion dst{ dstBuf, 0, bytes };
        SDL_UploadToGPUBuffer(copyPass, &src, &dst, true);
    };
    uploadSlice(s_dynMeshVB, meshVbOff, meshVbBytes);
    uploadSlice(s_dynMeshIB, meshIbOff, meshIbBytes);
    uploadSlice(s_dynLineVB, lineVbOff, lineVbBytes);
    SDL_EndGPUCopyPass(copyPass);
}

void RenderQueue3D::ExecuteRenderPass(SDL_GPUCommandBuffer* cmdBuf, SDL_GPURenderPass* renderPass) {
    if (!cmdBuf || !renderPass || s_commands.empty()) return;

    const MeshPSUniforms psLit = GpuShaders::BuildLightingUniforms(s_ambientBrightness, true);
    const MeshPSUniforms psUnlit = GpuShaders::BuildLightingUniforms(s_ambientBrightness, false);
    SDL_GPUSampler* sampler = GpuShaders::GetLinearSampler();
    SDL_GPUTexture* whiteTex = GpuShaders::GetWhiteTexture();
    SDL_GPUTexture* wireTex = GpuShaders::GetWireframeTexture();

    SDL_GPUGraphicsPipeline* boundPipe = nullptr;
    SDL_GPUTexture* boundTex = nullptr;
    int boundLightingState = -1;

    for (const DrawCommand& cmd : s_commands) {
        SDL_GPUGraphicsPipeline* pipe = GpuShaders::GetPipeline(cmd.pipeKey);
        if (!pipe) continue;
        if (pipe != boundPipe) {
            SDL_BindGPUGraphicsPipeline(renderPass, pipe);
            boundPipe = pipe;
        }

        if (cmd.kind == CmdKind::DynamicLines) {
            if (!s_dynLineVB || cmd.count == 0) continue;
            LineVSUniforms vsU{ s_viewProj, Vec4(1.0f, 1.0f, 1.0f, cmd.alpha) };
            SDL_PushGPUVertexUniformData(cmdBuf, 0, &vsU, sizeof(vsU));
            SDL_GPUBufferBinding vbBind{ s_dynLineVB, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);
            SDL_DrawGPUPrimitives(renderPass, cmd.count, 1, cmd.firstVertex, 0);
            continue;
        }

        SDL_GPUTexture* targetTex = cmd.useWireframeTex ? wireTex : whiteTex;
        if (targetTex && sampler && targetTex != boundTex) {
            SDL_GPUTextureSamplerBinding texBind{ targetTex, sampler };
            SDL_BindGPUFragmentSamplers(renderPass, 0, &texBind, 1);
            boundTex = targetTex;
        }

        const int lightState = cmd.lighting ? 1 : 0;
        if (lightState != boundLightingState) {
            const MeshPSUniforms& psU = cmd.lighting ? psLit : psUnlit;
            SDL_PushGPUFragmentUniformData(cmdBuf, 0, &psU, sizeof(psU));
            boundLightingState = lightState;
        }

        MeshVSUniforms vsU{ s_viewProj, cmd.world, Vec4(1.0f, 1.0f, 1.0f, cmd.alpha) };
        SDL_PushGPUVertexUniformData(cmdBuf, 0, &vsU, sizeof(vsU));

        if (cmd.kind == CmdKind::StaticIndexed) {
            SDL_GPUBufferBinding vbBind{ cmd.staticVB, 0 };
            SDL_GPUBufferBinding ibBind{ cmd.staticIB, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);
            SDL_BindGPUIndexBuffer(renderPass, &ibBind, SDL_GPU_INDEXELEMENTSIZE_16BIT);
            SDL_DrawGPUIndexedPrimitives(renderPass, cmd.count, 1, 0, 0, 0);
        }
        else if (cmd.kind == CmdKind::DynamicIndexed) {
            if (!s_dynMeshVB || !s_dynMeshIB) continue;
            SDL_GPUBufferBinding vbBind{ s_dynMeshVB, 0 };
            SDL_GPUBufferBinding ibBind{ s_dynMeshIB, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);
            SDL_BindGPUIndexBuffer(renderPass, &ibBind, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(renderPass, cmd.count, 1, cmd.firstIndex, 0, 0);
        }
        else if (cmd.kind == CmdKind::DynamicTriangles) {
            if (!s_dynMeshVB) continue;
            SDL_GPUBufferBinding vbBind{ s_dynMeshVB, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &vbBind, 1);
            SDL_DrawGPUPrimitives(renderPass, cmd.count, 1, cmd.firstVertex, 0);
        }
    }
}

} // namespace Core3D

