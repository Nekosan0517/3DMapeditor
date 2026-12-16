#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorInputState.h"

#include "core3d/PlatformInput.h"

namespace Core3D {

void EditorInputState::Poll(bool allowMouseInput, bool allowKeyboardInput) {
    m_allowMouseInput = allowMouseInput;
    m_allowKeyboardInput = allowKeyboardInput;

    const bool prevLeft = m_leftDown;
    const bool prevRight = m_rightDown;
    const bool prevMiddle = m_middleDown;

    PlatformInput::QueryMouse(m_mouseX, m_mouseY, m_leftDown, m_rightDown, m_middleDown);
    m_wheelDelta = PlatformInput::ConsumeWheelDelta();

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

    PlatformInput::QueryMouse(m_mouseX, m_mouseY, m_leftDown, m_rightDown, m_middleDown);

    m_suppressLeftUntilRelease = m_leftDown;
    m_suppressRightUntilRelease = m_rightDown;
    m_suppressMiddleUntilRelease = m_middleDown;

    m_canStartLeftAction = false;
    m_canContinueLeftDrag = false;
    m_canUseRightMouse = false;
    m_canUseMiddleMouse = false;
    m_leftJustPressed = false;
    m_rightJustPressed = false;

    PlatformInput::DrainWheelDelta();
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
    for (size_t i = 0; i < kEditorKeyCount; ++i) {
        m_currKeys[i] = PlatformInput::IsKeyDown(static_cast<EditorKey>(i));
    }
}

} // namespace Core3D
