#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ModelPlacement.h"

#include "core3d/JsonFileIO.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace Core3D {
namespace ModelPlacement {

namespace {

constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
constexpr float kMinScale = 0.0001f;
constexpr float kMaxScale = 1000.0f;
constexpr float kMaxOffset = 64.0f;

float SanitizeFinite(float v, float fallback) {
    return std::isfinite(v) ? v : fallback;
}

float SanitizeScale(float v) {
    v = SanitizeFinite(v, 1.0f);
    return std::clamp(v, kMinScale, kMaxScale);
}

float SanitizeOffset(float v) {
    v = SanitizeFinite(v, 0.0f);
    return std::clamp(v, -kMaxOffset, kMaxOffset);
}

float SanitizeRotationDeg(float v) {
    v = SanitizeFinite(v, 0.0f);
    v = std::fmod(v, 360.0f);
    if (v > 180.0f) v -= 360.0f;
    if (v < -180.0f) v += 360.0f;
    return v;
}

float ReadFloatOr(const nlohmann::json& arr, size_t idx, float fallback) {
    if (!arr.is_array() || idx >= arr.size() || !arr[idx].is_number()) {
        return fallback;
    }
    return arr[idx].get<float>();
}

} // namespace

ModelPlacementTransform Sanitize(const ModelPlacementTransform& t) {
    ModelPlacementTransform out = t;
    out.offsetX = SanitizeOffset(out.offsetX);
    out.offsetY = SanitizeOffset(out.offsetY);
    out.offsetZ = SanitizeOffset(out.offsetZ);
    out.scaleX = SanitizeScale(out.scaleX);
    out.scaleY = out.uniformScale ? out.scaleX : SanitizeScale(out.scaleY);
    out.scaleZ = out.uniformScale ? out.scaleX : SanitizeScale(out.scaleZ);
    out.rotDegX = SanitizeRotationDeg(out.rotDegX);
    out.rotDegY = SanitizeRotationDeg(out.rotDegY);
    out.rotDegZ = SanitizeRotationDeg(out.rotDegZ);
    return out;
}

MATRIX BuildLocalMatrix(const ModelPlacementTransform& t) {
    const ModelPlacementTransform s = Sanitize(t);
    MATRIX m = MGetScale(VGet(s.scaleX, s.scaleY, s.scaleZ));
    if (s.rotDegX != 0.0f) {
        m = MMult(m, MGetRotX(s.rotDegX * kDegToRad));
    }
    if (s.rotDegY != 0.0f) {
        m = MMult(m, MGetRotY(s.rotDegY * kDegToRad));
    }
    if (s.rotDegZ != 0.0f) {
        m = MMult(m, MGetRotZ(s.rotDegZ * kDegToRad));
    }
    if (s.offsetX != 0.0f || s.offsetY != 0.0f || s.offsetZ != 0.0f) {
        m = MMult(m, MGetTranslate(VGet(s.offsetX, s.offsetY, s.offsetZ)));
    }
    return m;
}

void ComputeTransformedBounds(
    const VECTOR& srcMin,
    const VECTOR& srcMax,
    const ModelPlacementTransform& t,
    VECTOR& outMin,
    VECTOR& outMax) {

    const MATRIX m = BuildLocalMatrix(t);
    const float xs[2] = { srcMin.x, srcMax.x };
    const float ys[2] = { srcMin.y, srcMax.y };
    const float zs[2] = { srcMin.z, srcMax.z };

    bool first = true;
    for (float x : xs) {
        for (float y : ys) {
            for (float z : zs) {
                const VECTOR p = VTransform(VGet(x, y, z), m);
                if (first) {
                    outMin = p;
                    outMax = p;
                    first = false;
                }
                else {
                    outMin.x = std::min(outMin.x, p.x);
                    outMin.y = std::min(outMin.y, p.y);
                    outMin.z = std::min(outMin.z, p.z);
                    outMax.x = std::max(outMax.x, p.x);
                    outMax.y = std::max(outMax.y, p.y);
                    outMax.z = std::max(outMax.z, p.z);
                }
            }
        }
    }
}

ModelPlacementTransform ComputeAutoFitTransform(
    const VECTOR& srcMin,
    const VECTOR& srcMax,
    bool alignBottom,
    float targetExtent) {

    ModelPlacementTransform t{};
    const float sizeX = srcMax.x - srcMin.x;
    const float sizeY = srcMax.y - srcMin.y;
    const float sizeZ = srcMax.z - srcMin.z;
    const float maxDim = std::max({ sizeX, sizeY, sizeZ });

    const float extent = std::clamp(SanitizeFinite(targetExtent, 1.0f), 0.05f, 16.0f);
    const float scale = (maxDim > 1e-6f) ? SanitizeScale(extent / maxDim) : 1.0f;

    t.scaleX = scale;
    t.scaleY = scale;
    t.scaleZ = scale;
    t.uniformScale = true;
    AlignToBlockSlot(srcMin, srcMax, t, 0, alignBottom ? -1 : 0, 0);
    return Sanitize(t);
}

void AlignToBlockSlot(
    const VECTOR& srcMin,
    const VECTOR& srcMax,
    ModelPlacementTransform& t,
    int slotX,
    int slotY,
    int slotZ) {

    VECTOR curMin{}, curMax{};
    ComputeTransformedBounds(srcMin, srcMax, t, curMin, curMax);

    auto adjustAxis = [](float bMin, float bMax, int slot, float& offset) {
        if (slot == kAlignKeep) {
            return;
        }
        if (slot < 0) {
            offset += (-0.5f - bMin);
        }
        else if (slot > 0) {
            offset += (0.5f - bMax);
        }
        else {
            offset += -0.5f * (bMin + bMax);
        }
    };

    adjustAxis(curMin.x, curMax.x, slotX, t.offsetX);
    adjustAxis(curMin.y, curMax.y, slotY, t.offsetY);
    adjustAxis(curMin.z, curMax.z, slotZ, t.offsetZ);
    t = Sanitize(t);
}

std::filesystem::path GetSidecarPath(const std::filesystem::path& modelPath) {
    return PathUtils::PathFromUtf8(PathUtils::PathToUtf8(modelPath) + kSidecarSuffix);
}

bool LoadSidecar(const std::filesystem::path& modelPath, ModelPlacementTransform& outTransform) {
    const std::filesystem::path sidecar = GetSidecarPath(modelPath);
    std::error_code ec;
    if (!std::filesystem::exists(sidecar, ec) || ec) {
        return false;
    }

    nlohmann::json root;
    if (!JsonFileIO::ReadJsonFile(sidecar, root)) {
        return false;
    }

    ModelPlacementTransform loaded{};
    if (root.contains("offset")) {
        loaded.offsetX = ReadFloatOr(root["offset"], 0, 0.0f);
        loaded.offsetY = ReadFloatOr(root["offset"], 1, 0.0f);
        loaded.offsetZ = ReadFloatOr(root["offset"], 2, 0.0f);
    }
    if (root.contains("scale")) {
        loaded.scaleX = ReadFloatOr(root["scale"], 0, 1.0f);
        loaded.scaleY = ReadFloatOr(root["scale"], 1, loaded.scaleX);
        loaded.scaleZ = ReadFloatOr(root["scale"], 2, loaded.scaleX);
    }
    if (root.contains("rotationDeg")) {
        loaded.rotDegX = ReadFloatOr(root["rotationDeg"], 0, 0.0f);
        loaded.rotDegY = ReadFloatOr(root["rotationDeg"], 1, 0.0f);
        loaded.rotDegZ = ReadFloatOr(root["rotationDeg"], 2, 0.0f);
    }
    loaded.uniformScale = root.value("uniformScale",
        std::abs(loaded.scaleX - loaded.scaleY) < 1e-5f &&
        std::abs(loaded.scaleX - loaded.scaleZ) < 1e-5f);

    outTransform = Sanitize(loaded);
    return true;
}

bool SaveSidecar(
    const std::filesystem::path& modelPath,
    const ModelPlacementTransform& transform,
    std::string* outError) {

    const ModelPlacementTransform s = Sanitize(transform);
    nlohmann::json root;
    root["format"] = "3d-voxel-model-placement";
    root["version"] = 1;
    root["offset"] = { s.offsetX, s.offsetY, s.offsetZ };
    root["scale"] = { s.scaleX, s.scaleY, s.scaleZ };
    root["rotationDeg"] = { s.rotDegX, s.rotDegY, s.rotDegZ };
    root["uniformScale"] = s.uniformScale;

    return JsonFileIO::WriteJsonFile(GetSidecarPath(modelPath), root, { 2, false }, outError);
}

} // namespace ModelPlacement
} // namespace Core3D

