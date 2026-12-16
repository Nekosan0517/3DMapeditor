#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorInputState.h"

#include "DxLib.h"

namespace Core3D {

namespace {

int ToDxKeyCode(EditorKey key) noexcept {
    switch (key) {
        case EditorKey::Key1:      return KEY_INPUT_1;
        case EditorKey::Key2:      return KEY_INPUT_2;
        case EditorKey::Key3:      return KEY_INPUT_3;
        case EditorKey::Key4:      return KEY_INPUT_4;
        case EditorKey::Key5:      return KEY_INPUT_5;
        case EditorKey::Key6:      return KEY_INPUT_6;
        case EditorKey::A:         return KEY_INPUT_A;
        case EditorKey::C:         return KEY_INPUT_C;
        case EditorKey::D:         return KEY_INPUT_D;
        case EditorKey::E:         return KEY_INPUT_E;
        case EditorKey::I:         return KEY_INPUT_I;
        case EditorKey::Q:         return KEY_INPUT_Q;
        case EditorKey::R:         return KEY_INPUT_R;
        case EditorKey::S:         return KEY_INPUT_S;
        case EditorKey::V:         return KEY_INPUT_V;
        case EditorKey::W:         return KEY_INPUT_W;
        case EditorKey::X:         return KEY_INPUT_X;
        case EditorKey::Y:         return KEY_INPUT_Y;
        case EditorKey::Z:         return KEY_INPUT_Z;
        case EditorKey::Escape:    return KEY_INPUT_ESCAPE;
        case EditorKey::Return:    return KEY_INPUT_RETURN;
        case EditorKey::Delete:    return KEY_INPUT_DELETE;
        case EditorKey::Backspace: return KEY_INPUT_BACK;
        case EditorKey::Up:        return KEY_INPUT_UP;
        case EditorKey::Down:      return KEY_INPUT_DOWN;
        case EditorKey::Left:      return KEY_INPUT_LEFT;
        case EditorKey::Right:     return KEY_INPUT_RIGHT;
        case EditorKey::LShift:    return KEY_INPUT_LSHIFT;
        case EditorKey::RShift:    return KEY_INPUT_RSHIFT;
        case EditorKey::LCtrl:     return KEY_INPUT_LCONTROL;
        case EditorKey::RCtrl:     return KEY_INPUT_RCONTROL;
        case EditorKey::LAlt:      return KEY_INPUT_LALT;
        case EditorKey::RAlt:      return KEY_INPUT_RALT;
        default:                   return -1;
    }
}

} // namespace

void EditorInputState::Poll(bool allowMouseInput, bool allowKeyboardInput) {
    m_allowMouseInput = allowMouseInput;
    m_allowKeyboardInput = allowKeyboardInput;

    GetMousePoint(&m_mouseX, &m_mouseY);
    m_wheelDelta = static_cast<float>(GetMouseWheelRotVol());

    const int mouseButtons = GetMouseInput();
    const bool prevLeft = m_leftDown;
    const bool prevRight = m_rightDown;
    const bool prevMiddle = m_middleDown;

    m_leftDown = (mouseButtons & MOUSE_INPUT_LEFT) != 0;
    m_rightDown = (mouseButtons & MOUSE_INPUT_RIGHT) != 0;
    m_middleDown = (mouseButtons & MOUSE_INPUT_MIDDLE) != 0;

    if (!m_leftDown) {
        m_suppressLeftUntilRelease = false;
    }
    if (!m_rightDown) {
        m_suppressRightUntilRelease = false;
    }
    if (!m_middleDown) {
        m_suppressMiddleUntilRelease = false;
    }

    if (!allowMouseInput) {
        if (m_leftDown && !prevLeft) {
            m_suppressLeftUntilRelease = true;
        }
        if (m_rightDown && !prevRight) {
            m_suppressRightUntilRelease = true;
        }
        if (m_middleDown && !prevMiddle) {
            m_suppressMiddleUntilRelease = true;
        }
    }

    m_canStartLeftAction = allowMouseInput && !m_suppressLeftUntilRelease;
    m_canContinueLeftDrag = !m_suppressLeftUntilRelease && (allowMouseInput || (prevLeft && m_leftDown));
    m_canUseRightMouse = !m_suppressRightUntilRelease && (allowMouseInput || (prevRight && m_rightDown));
    m_canUseMiddleMouse = !m_suppressMiddleUntilRelease && (allowMouseInput || (prevMiddle && m_middleDown));
    m_leftJustPressed = m_canStartLeftAction && m_leftDown && !prevLeft;
    m_rightJustPressed = allowMouseInput && !m_suppressRightUntilRelease && m_rightDown && !prevRight;

    PollKeyStates();
    m_shiftHeld = allowKeyboardInput &&
        (IsKeyDown(EditorKey::LShift) || IsKeyDown(EditorKey::RShift));
    m_ctrlHeld = allowKeyboardInput &&
        (IsKeyDown(EditorKey::LCtrl) || IsKeyDown(EditorKey::RCtrl));
    m_altHeld = allowKeyboardInput &&
        (IsKeyDown(EditorKey::LAlt) || IsKeyDown(EditorKey::RAlt));
}

void EditorInputState::SyncOnActivated() {
    SyncCurrentInputState();
}

void EditorInputState::SyncAfterModal() {
    SyncCurrentInputState();
}

void EditorInputState::SyncCurrentInputState() {
    m_allowMouseInput = false;
    m_allowKeyboardInput = false;

    GetMousePoint(&m_mouseX, &m_mouseY);
    const int mouseButtons = GetMouseInput();
    m_leftDown = (mouseButtons & MOUSE_INPUT_LEFT) != 0;
    m_rightDown = (mouseButtons & MOUSE_INPUT_RIGHT) != 0;
    m_middleDown = (mouseButtons & MOUSE_INPUT_MIDDLE) != 0;

    m_suppressLeftUntilRelease = m_leftDown;
    m_suppressRightUntilRelease = m_rightDown;
    m_suppressMiddleUntilRelease = m_middleDown;

    m_canStartLeftAction = false;
    m_canContinueLeftDrag = false;
    m_canUseRightMouse = false;
    m_canUseMiddleMouse = false;
    m_leftJustPressed = false;
    m_rightJustPressed = false;

    // Drain any wheel ticks accumulated during tab switch or modal dialog.
    GetMouseWheelRotVol();
    m_wheelDelta = 0.0f;

    PollKeyStates();
    m_prevKeys = m_currKeys;
    m_shiftHeld = false;
    m_ctrlHeld = false;
    m_altHeld = false;
}

bool EditorInputState::IsKeyDown(EditorKey key) const {
    const size_t idx = static_cast<size_t>(key);
    return (idx < kEditorKeyCount) && m_currKeys[idx];
}

bool EditorInputState::IsKeyJustPressed(EditorKey key) const {
    const size_t idx = static_cast<size_t>(key);
    return (idx < kEditorKeyCount) && m_currKeys[idx] && !m_prevKeys[idx];
}

void EditorInputState::PollKeyStates() {
    m_prevKeys = m_currKeys;
    char keyBuf[256] = {};
    if (GetHitKeyStateAll(keyBuf) == 0) {
        for (size_t i = 0; i < kEditorKeyCount; ++i) {
            const int dxCode = ToDxKeyCode(static_cast<EditorKey>(i));
            m_currKeys[i] = (dxCode >= 0 && dxCode < 256) ? (keyBuf[dxCode] != 0) : false;
        }
    }
    else {
        m_currKeys.fill(false);
    }
}

} // namespace Core3D
