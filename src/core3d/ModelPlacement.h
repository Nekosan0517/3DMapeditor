#pragma once

#include "core3d/Math3D.h"
#include "core3d/VoxelTypes.h"
#include <filesystem>
#include <string>

namespace Core3D {

// Local-space placement of a 3D model inside a single unit block [-0.5, +0.5]^3.
// Applied in order: Scale -> Rotate(X, Y, Z) -> Translate(offset), before block world orientation.
struct ModelPlacementTransform {
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float offsetZ = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float scaleZ = 1.0f;
    float rotDegX = 0.0f;
    float rotDegY = 0.0f;
    float rotDegZ = 0.0f;
    bool uniformScale = true;

    bool IsIdentity() const noexcept {
        return offsetX == 0.0f && offsetY == 0.0f && offsetZ == 0.0f &&
            scaleX == 1.0f && scaleY == 1.0f && scaleZ == 1.0f &&
            rotDegX == 0.0f && rotDegY == 0.0f && rotDegZ == 0.0f;
    }

    bool operator==(const ModelPlacementTransform&) const = default;
};

namespace ModelPlacement {

inline constexpr const char* kSidecarSuffix = ".vmodel.json";
inline constexpr int kAlignKeep = 2;

// Sanitizes scale/rotation/offset to finite, safe values.
ModelPlacementTransform Sanitize(const ModelPlacementTransform& t);

// Builds the local-space column-vector matrix (Scale -> RotX -> RotY -> RotZ -> Translate).
Mat4 BuildLocalMatrix(const ModelPlacementTransform& t);

// Computes the axis-aligned bounding box of [srcMin, srcMax] after applying transform t.
void ComputeTransformedBounds(
    const Vec3& srcMin,
    const Vec3& srcMax,
    const ModelPlacementTransform& t,
    Vec3& outMin,
    Vec3& outMax);

// Computes a uniform-scale transform that fits the model inside the target footprint box
// (scaled by targetExtentRatio, default 1.0 = exact footprint bounds).
// If alignBottom is true, places the model's bottom at Y = -footprint.y * 0.5; otherwise centers at (0, 0, 0).
ModelPlacementTransform ComputeAutoFitTransform(
    const Vec3& srcMin,
    const Vec3& srcMax,
    bool alignBottom,
    float targetExtentRatio = 1.0f,
    BlockFootprint footprint = {});

// Adjusts only offsetX/Y/Z so the transformed model aligns to a slot inside [-sx/2, +sx/2] x [-sy/2, +sy/2] x [-sz/2, +sz/2].
// Each slot parameter: -1 = min edge, 0 = center (0.0), +1 = max edge, kAlignKeep = unchanged.
void AlignToBlockSlot(
    const Vec3& srcMin,
    const Vec3& srcMax,
    ModelPlacementTransform& t,
    int slotX,
    int slotY,
    int slotZ,
    BlockFootprint footprint = {});

// Sidecar JSON (<modelPath>.vmodel.json) persistence for user_blocks models.
std::filesystem::path GetSidecarPath(const std::filesystem::path& modelPath);
bool LoadSidecar(
    const std::filesystem::path& modelPath,
    ModelPlacementTransform& outTransform,
    BlockFootprint* outFootprint = nullptr);
bool SaveSidecar(
    const std::filesystem::path& modelPath,
    const ModelPlacementTransform& transform,
    BlockFootprint footprint = {},
    std::string* outError = nullptr);

} // namespace ModelPlacement

} // namespace Core3D

