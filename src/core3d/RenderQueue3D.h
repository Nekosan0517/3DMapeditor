#pragma once

#include "core3d/Camera3D.h"
#include "core3d/GpuShaders.h"
#include "core3d/Math3D.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <vector>

namespace Core3D {

struct RenderState3D {
    Mat4 world = Mat4Identity();
    bool lighting = true;
    bool depthTest = true;
    bool depthWrite = true;
    bool backCull = true;
    float alpha = 1.0f;
};

// Two-phase 3D render queue for SDL_GPU:
//   1) Record phase (outside render pass): accumulates static draw commands + dynamic mesh/line vertices.
//   2) Upload phase (CopyPass) & Execute phase (RenderPass): uploads once and issues batched GPU draws.
class RenderQueue3D {
public:
    static void BeginScene(const Camera3D& camera, float ambientBrightness = 1.0f);
    static void EndScene();
    static void ClearFrame();
    static void Shutdown();

    static RenderState3D& State();

    static void DrawStaticIndexed(
        SDL_GPUBuffer* vertexBuffer,
        SDL_GPUBuffer* indexBuffer,
        uint32_t indexCount,
        bool useWireframeTex = false);

    static void DrawDynamicIndexed(
        const std::vector<Vertex3D>& vertices,
        const std::vector<unsigned short>& indices,
        bool useWireframeTex = false,
        float alphaOverride = -1.0f);

    static void DrawDynamicTriangles(
        const std::vector<Vertex3D>& vertices,
        bool useWireframeTex = false,
        float alphaOverride = -1.0f);

    static void AddLine(const Vec3& a, const Vec3& b, const ColorU8& color);
    static void AddWireBox(const Vec3& bMin, const Vec3& bMax, const ColorU8& color);
    static void AddSolidBox(const Vec3& bMin, const Vec3& bMax, const ColorU8& color, float alpha);

    static void UploadFrameData(SDL_GPUCommandBuffer* cmdBuf);
    static void ExecuteRenderPass(SDL_GPUCommandBuffer* cmdBuf, SDL_GPURenderPass* renderPass);

private:
    enum class CmdKind : uint8_t {
        StaticIndexed,
        DynamicIndexed,
        DynamicTriangles,
        DynamicLines
    };

    struct DrawCommand {
        CmdKind kind = CmdKind::StaticIndexed;
        PipelineKey pipeKey{};
        Mat4 world = Mat4Identity();
        bool lighting = true;
        bool useWireframeTex = false;
        float alpha = 1.0f;

        SDL_GPUBuffer* staticVB = nullptr;
        SDL_GPUBuffer* staticIB = nullptr;
        uint32_t firstVertex = 0;
        uint32_t firstIndex = 0;
        uint32_t count = 0; // indexCount for indexed, vertexCount for non-indexed
    };

    static bool EnsureDynamicBuffer(
        SDL_GPUBuffer*& buf,
        uint32_t& capacityBytes,
        uint32_t requiredBytes,
        SDL_GPUBufferUsageFlags usage);

    static bool EnsureTransferBuffer(uint32_t requiredBytes);

    static Mat4 s_viewProj;
    static float s_ambientBrightness;
    static RenderState3D s_state;
    static std::vector<DrawCommand> s_commands;
    static std::vector<Vertex3D> s_dynMeshVerts;
    static std::vector<uint32_t> s_dynMeshIndices;
    static std::vector<LineVertex3D> s_dynLineVerts;

    static SDL_GPUBuffer* s_dynMeshVB;
    static uint32_t s_dynMeshVBCap;
    static SDL_GPUBuffer* s_dynMeshIB;
    static uint32_t s_dynMeshIBCap;
    static SDL_GPUBuffer* s_dynLineVB;
    static uint32_t s_dynLineVBCap;
    static SDL_GPUTransferBuffer* s_transferBuf;
    static uint32_t s_transferCap;
};

} // namespace Core3D

