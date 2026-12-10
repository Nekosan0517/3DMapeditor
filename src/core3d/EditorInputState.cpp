#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorInputState.h"

#include "DxLib.h"

namespace Core3D {

void EditorInputState::Poll(bool allowMouseInput, bool allowKeyboardInput) {
    m_allowMouseInput = allowMouseInput;
    m_allowKeyboardInput = allowKeyboardInput;

    GetMousePoint(&m_mouseX, &m_mouseY);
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
        (m_currKeys[KEY_INPUT_LSHIFT] || m_currKeys[KEY_INPUT_RSHIFT]);
    m_ctrlHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LCONTROL] || m_currKeys[KEY_INPUT_RCONTROL]);
    m_altHeld = allowKeyboardInput &&
        (m_currKeys[KEY_INPUT_LALT] || m_currKeys[KEY_INPUT_RALT]);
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

    PollKeyStates();
    m_prevKeys = m_currKeys;
    m_shiftHeld = false;
    m_ctrlHeld = false;
    m_altHeld = false;
}

bool EditorInputState::IsKeyDown(int keyCode) const {
    return (keyCode >= 0 && keyCode < 256) &&
           m_currKeys[static_cast<size_t>(keyCode)];
}

bool EditorInputState::IsKeyJustPressed(int keyCode) const {
    return (keyCode >= 0 && keyCode < 256) &&
           m_currKeys[static_cast<size_t>(keyCode)] &&
           !m_prevKeys[static_cast<size_t>(keyCode)];
}

void EditorInputState::PollKeyStates() {
    m_prevKeys = m_currKeys;
    char keyBuf[256] = {};
    if (GetHitKeyStateAll(keyBuf) == 0) {
        for (size_t i = 0; i < 256; ++i) {
            m_currKeys[i] = (keyBuf[i] != 0);
        }
    }
    else {
        m_currKeys.fill(false);
    }
}

} // namespace Core3D

