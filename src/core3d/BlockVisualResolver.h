#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/VoxelFaceTable.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace Core3D {

// Canonical orientation arrow layout ratios (relative to voxelSize) and colors shared by chunk & preview renderers.
namespace OrientationArrowLayout {
inline constexpr float kStemLenRatio = 0.72f;
inline constexpr float kHeadBaseRatio = 0.48f;
inline constexpr float kUpMarkerLenRatio = 0.34f;
inline constexpr float kLineHeadHalfWidthRatio = 0.16f;
inline constexpr float kPrismHeadHalfWidthRatio = 0.13f;
inline constexpr float kPrismShaftHalfWidthRatio = 0.045f;
inline constexpr ColorRGB kUpColor{ 255, 140, 255 };
inline constexpr ColorRGB kChunkArrowColor{ 255, 230, 80 };
} // namespace OrientationArrowLayout

struct ResolvedBlockVisual {
    bool isOpaqueSolidCube = true;
    ColorRGB solidColor{ 180, 180, 180 };
    std::shared_ptr<const ModelData3D> model;
    bool isUserVoxel = false;
    bool isEmissive = false;
    BlockLightSpec light{};
    uint8_t localOpaqueFaceMask = kAllVoxelFacesMask;
    ModelPlacementTransform modelTransform{};
    Mat4 localMatrix = Mat4Identity();
};

using BlockVisualCache = std::unordered_map<std::string, ResolvedBlockVisual>;

// Resolves display color for a block (custom color -> registry definition color -> fallback).
ColorRGB ResolveBlockColor(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ColorRGB fallback = ColorRGB{ 180, 180, 180 });

// Resolves model path for a block (empty if custom-colored; otherwise block override -> registry default).
std::string ResolveBlockModelPath(const VoxelBlock& block, const BlockRegistry& registry);

// Resolves full render visual (solid cube vs user voxel vs external model) using a per-build cache.
// Returns a reference to either the cache entry (zero copy) or scratch (for custom-colored/override blocks).
const ResolvedBlockVisual& ResolveBlockVisualRef(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    BlockVisualCache& cache,
    ResolvedBlockVisual& scratch);

// Convenience value-returning wrapper around ResolveBlockVisualRef.
ResolvedBlockVisual ResolveBlockVisual(
    const VoxelBlock& block,
    const BlockRegistry& registry,
    ModelCache& modelCache,
    BlockVisualCache& cache);

} // namespace Core3D
