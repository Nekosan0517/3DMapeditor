#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/PlatformInput.h"

#include <SDL3/SDL.h>

namespace Core3D {

float PlatformInput::s_wheelDelta = 0.0f;
bool PlatformInput::s_quitRequested = false;
bool PlatformInput::s_minimized = false;
bool PlatformInput::s_focusLost = false;
bool PlatformInput::s_resized = false;

namespace {

SDL_Scancode ToSdlScancode(EditorKey key) noexcept {
    switch (key) {
        case EditorKey::Key1:      return SDL_SCANCODE_1;
        case EditorKey::Key2:      return SDL_SCANCODE_2;
        case EditorKey::Key3:      return SDL_SCANCODE_3;
        case EditorKey::Key4:      return SDL_SCANCODE_4;
        case EditorKey::Key5:      return SDL_SCANCODE_5;
        case EditorKey::Key6:      return SDL_SCANCODE_6;
        case EditorKey::A:         return SDL_SCANCODE_A;
        case EditorKey::C:         return SDL_SCANCODE_C;
        case EditorKey::D:         return SDL_SCANCODE_D;
        case EditorKey::E:         return SDL_SCANCODE_E;
        case EditorKey::I:         return SDL_SCANCODE_I;
        case EditorKey::Q:         return SDL_SCANCODE_Q;
        case EditorKey::R:         return SDL_SCANCODE_R;
        case EditorKey::S:         return SDL_SCANCODE_S;
        case EditorKey::V:         return SDL_SCANCODE_V;
        case EditorKey::W:         return SDL_SCANCODE_W;
        case EditorKey::X:         return SDL_SCANCODE_X;
        case EditorKey::Y:         return SDL_SCANCODE_Y;
        case EditorKey::Z:         return SDL_SCANCODE_Z;
        case EditorKey::Escape:    return SDL_SCANCODE_ESCAPE;
        case EditorKey::Return:    return SDL_SCANCODE_RETURN;
        case EditorKey::Delete:    return SDL_SCANCODE_DELETE;
        case EditorKey::Backspace: return SDL_SCANCODE_BACKSPACE;
        case EditorKey::Up:        return SDL_SCANCODE_UP;
        case EditorKey::Down:      return SDL_SCANCODE_DOWN;
        case EditorKey::Left:      return SDL_SCANCODE_LEFT;
        case EditorKey::Right:     return SDL_SCANCODE_RIGHT;
        case EditorKey::LShift:    return SDL_SCANCODE_LSHIFT;
        case EditorKey::RShift:    return SDL_SCANCODE_RSHIFT;
        case EditorKey::LCtrl:     return SDL_SCANCODE_LCTRL;
        case EditorKey::RCtrl:     return SDL_SCANCODE_RCTRL;
        case EditorKey::LAlt:      return SDL_SCANCODE_LALT;
        case EditorKey::RAlt:      return SDL_SCANCODE_RALT;
        default:                   return SDL_SCANCODE_UNKNOWN;
    }
}

} // namespace

void PlatformInput::BeginFrame() {
    s_wheelDelta = 0.0f;
}

void PlatformInput::ProcessEvent(const SDL_Event& ev) {
    switch (ev.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            s_quitRequested = true;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            s_wheelDelta += ev.wheel.y;
            break;
        case SDL_EVENT_WINDOW_MINIMIZED:
            s_minimized = true;
            s_focusLost = true;
            break;
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_SHOWN:
            s_minimized = false;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            s_focusLost = true;
            break;
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            s_resized = true;
            break;
        default:
            break;
    }
}

void PlatformInput::QueryMouse(int& outX, int& outY, bool& outLeft, bool& outRight, bool& outMiddle) {
    float fx = 0.0f;
    float fy = 0.0f;
    const SDL_MouseButtonFlags buttons = SDL_GetMouseState(&fx, &fy);
    outX = static_cast<int>(fx);
    outY = static_cast<int>(fy);
    outLeft = (buttons & SDL_BUTTON_LMASK) != 0;
    outRight = (buttons & SDL_BUTTON_RMASK) != 0;
    outMiddle = (buttons & SDL_BUTTON_MMASK) != 0;
}

float PlatformInput::PeekWheelDelta() {
    return s_wheelDelta;
}

float PlatformInput::ConsumeWheelDelta() {
    const float v = s_wheelDelta;
    s_wheelDelta = 0.0f;
    return v;
}

void PlatformInput::DrainWheelDelta() {
    s_wheelDelta = 0.0f;
}

bool PlatformInput::IsKeyDown(EditorKey key) {
    const SDL_Scancode sc = ToSdlScancode(key);
    if (sc == SDL_SCANCODE_UNKNOWN) {
        return false;
    }
    int numKeys = 0;
    const bool* state = SDL_GetKeyboardState(&numKeys);
    if (!state || static_cast<int>(sc) >= numKeys) {
        return false;
    }
    return state[sc];
}

bool PlatformInput::IsQuitRequested() {
    return s_quitRequested;
}

bool PlatformInput::IsMinimized() {
    return s_minimized;
}

bool PlatformInput::ConsumeFocusLost() {
    const bool v = s_focusLost;
    s_focusLost = false;
    return v;
}

bool PlatformInput::ConsumeResized() {
    const bool v = s_resized;
    s_resized = false;
    return v;
}

} // namespace Core3D

