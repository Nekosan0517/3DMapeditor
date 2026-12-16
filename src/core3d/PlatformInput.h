#pragma once

#include "core3d/EditorKey.h"
#include <SDL3/SDL_events.h>

namespace Core3D {

// Frame-level SDL3 input & window event state consumed by EditorInputState and the main loop.
class PlatformInput {
public:
    static void BeginFrame();
    static void ProcessEvent(const SDL_Event& ev);

    static void QueryMouse(int& outX, int& outY, bool& outLeft, bool& outRight, bool& outMiddle);
    static float PeekWheelDelta();
    static float ConsumeWheelDelta();
    static void DrainWheelDelta();
    static bool IsKeyDown(EditorKey key);

    static bool IsQuitRequested();
    static bool IsMinimized();
    static bool ConsumeFocusLost();
    static bool ConsumeResized();

private:
    static float s_wheelDelta;
    static bool s_quitRequested;
    static bool s_minimized;
    static bool s_focusLost;
    static bool s_resized;
};

} // namespace Core3D

