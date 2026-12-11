#pragma once

#include "core3d/ModelImportSession.h"
#include <functional>

namespace Core3D {

struct ModelImportUICallbacks {
    std::function<void()> onConfirm;
    std::function<void()> onCancel;
};

namespace ModelImportUI {

void Render(
    ModelImportSession& session,
    int screenWidth,
    int screenHeight,
    const ModelImportUICallbacks& callbacks,
    float topOffsetY = 10.0f);

} // namespace ModelImportUI

} // namespace Core3D

