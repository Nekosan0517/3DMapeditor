#pragma once

#include "core3d/VoxelTypes.h"

namespace Core3D {
namespace ModelImportPreviewDraw {

void DrawPreviewGrid(BlockFootprint footprint);
void DrawAdjacentBlockGuides(BlockFootprint footprint);
void DrawFootprintFrame(BlockFootprint footprint);
void DrawAxesAndFrontArrow(BlockFootprint footprint);

} // namespace ModelImportPreviewDraw
} // namespace Core3D

