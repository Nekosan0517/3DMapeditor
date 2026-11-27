#include "app/InputManager.h"
#include "DxLib.h"
#include <cstring> // memcpy のために必要

// --- 静的メンバー変数の実体定義 ---
char InputManager::keyState[256] = { 0 };
char InputManager::oldKeyState[256] = { 0 };
int InputManager::m_mouseButtonState = 0;
int InputManager::m_oldMouseButtonState = 0;
int InputManager::m_mouseWheelScroll = 0;
int InputManager::m_cursorX = 0;
int InputManager::m_cursorY = 0;

/**
 * @brief 毎フレーム入力状態を更新します。
 */
void InputManager::Update() {
    // 1フレーム前の状態として現在のキー状態をコピー (memcpyで高速化)
    memcpy(oldKeyState, keyState, sizeof(keyState));

    // 現在のキー状態をDxLibから取得
    GetHitKeyStateAll(keyState);

    // マウスボタンの状態も同様に更新
    m_oldMouseButtonState = m_mouseButtonState;
    m_mouseButtonState = GetMouseInput();

    // マウスホイールとカーソル座標を更新
    m_mouseWheelScroll = GetMouseWheelRotVol();
    GetMousePoint(&m_cursorX, &m_cursorY);
}

// キーが押されているか（現在形）
bool InputManager::IsKeyDown(int keyCode) {
    if (keyCode < 0 || keyCode >= 256) return false;
    return keyState[keyCode] == 1;
}

// キーが押された瞬間か（過去形）
bool InputManager::IsKeyPressed(int keyCode) {
    if (keyCode < 0 || keyCode >= 256) return false;
    return keyState[keyCode] == 1 && oldKeyState[keyCode] == 0;
}

// キーが離された瞬間か
bool InputManager::IsKeyReleased(int keyCode) {
    if (keyCode < 0 || keyCode >= 256) return false;
    return keyState[keyCode] == 0 && oldKeyState[keyCode] == 1;
}

// マウスボタンが押されているか
bool InputManager::IsMouseButtonDown(int mouseButtonCode) {
    return (m_mouseButtonState & mouseButtonCode) != 0;
}

// マウスボタンが押された瞬間か
bool InputManager::IsMouseButtonPressed(int mouseButtonCode) {
    return ((m_mouseButtonState & mouseButtonCode) != 0) && ((m_oldMouseButtonState & mouseButtonCode) == 0);
}

// マウスボタンが離された瞬間か
bool InputManager::IsMouseButtonReleased(int mouseButtonCode) {
    return ((m_mouseButtonState & mouseButtonCode) == 0) && ((m_oldMouseButtonState & mouseButtonCode) != 0);
}

// マウスホイールの回転量を取得
int InputManager::GetMouseWheelScroll() {
    return m_mouseWheelScroll;
}

// マウスカーソルのX座標を取得
int InputManager::GetCursorX() {
    return m_cursorX;
}

// マウスカーソルのY座標を取得
int InputManager::GetCursorY() {
    return m_cursorY;
}

// マウスカーソルのXY座標をまとめて取得
void InputManager::GetCursorPosition(int* outX, int* outY) {
    if (outX) *outX = m_cursorX;
    if (outY) *outY = m_cursorY;
}