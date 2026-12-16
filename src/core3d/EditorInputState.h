#pragma once

#include "core3d/EditorKey.h"
#include <array>

namespace Core3D {

// Per-frame snapshot of mouse & keyboard input with edge detection and UI click-through suppression.
class EditorInputState {
public:
    void Poll(bool allowMouseInput, bool allowKeyboardInput);
    void SyncOnActivated();
    void SyncAfterModal();

    int GetMouseX() const { return m_mouseX; }
    int GetMouseY() const { return m_mouseY; }
    float GetMouseWheelDelta() const { return m_wheelDelta; }
    bool IsMouseAllowed() const { return m_allowMouseInput; }
    bool IsKeyboardAllowed() const { return m_allowKeyboardInput; }

    bool IsLeftMouseDown() const { return m_leftDown; }
    bool IsRightMouseDown() const { return m_rightDown; }
    bool IsMiddleMouseDown() const { return m_middleDown; }
    bool CanStartLeftAction() const { return m_canStartLeftAction; }
    bool CanContinueLeftDrag() const { return m_canContinueLeftDrag; }
    bool CanUseRightMouse() const { return m_canUseRightMouse; }
    bool CanUseMiddleMouse() const { return m_canUseMiddleMouse; }
    bool IsLeftMouseJustPressed() const { return m_leftJustPressed; }
    bool IsRightMouseJustPressed() const { return m_rightJustPressed; }

    bool IsKeyDown(EditorKey key) const;
    bool IsKeyJustPressed(EditorKey key) const;
    bool IsShiftHeld() const { return m_shiftHeld; }
    bool IsCtrlHeld() const { return m_ctrlHeld; }
    bool IsAltHeld() const { return m_altHeld; }

private:
    void SyncCurrentInputState();
    void PollKeyStates();

    int m_mouseX = 0;
    int m_mouseY = 0;
    float m_wheelDelta = 0.0f;
    bool m_allowMouseInput = false;
    bool m_allowKeyboardInput = false;

    bool m_leftDown = false;
    bool m_rightDown = false;
    bool m_middleDown = false;
    bool m_canStartLeftAction = false;
    bool m_canContinueLeftDrag = false;
    bool m_canUseRightMouse = false;
    bool m_canUseMiddleMouse = false;
    bool m_leftJustPressed = false;
    bool m_rightJustPressed = false;
    bool m_suppressLeftUntilRelease = false;
    bool m_suppressRightUntilRelease = false;
    bool m_suppressMiddleUntilRelease = false;

    std::array<bool, kEditorKeyCount> m_prevKeys{};
    std::array<bool, kEditorKeyCount> m_currKeys{};
    bool m_shiftHeld = false;
    bool m_ctrlHeld = false;
    bool m_altHeld = false;
};

} // namespace Core3D
