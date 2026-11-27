#pragma once

/**
 * @brief キーボードとマウスの入力を一元管理する静的クラス。
 * * DxLibの入力関数をラップし、「押された瞬間」「押下中」「離された瞬間」を
 * 簡単に判定できるインターフェースを提供します。
 */
class InputManager {
private:
    // 現在のフレームのキー入力状態を保持する配列
    static char keyState[256];
    // 1フレーム前のキー入力状態を保持する配列
    static char oldKeyState[256];

    // 現在のフレームのマウスボタンの状態
    static int m_mouseButtonState;
    // 1フレーム前のマウスボタンの状態
    static int m_oldMouseButtonState;

    // マウスホイールの回転量
    static int m_mouseWheelScroll;
    // マウスカーソルのX, Y座標
    static int m_cursorX, m_cursorY;

public:
    // 毎フレームの最初に呼び出し、入力状態を更新する
    static void Update();

    // 指定キーが現在押されているか
    static bool IsKeyDown(int keyCode);
    // 指定キーがこのフレームで押された瞬間か
    static bool IsKeyPressed(int keyCode);
    // 指定キーがこのフレームで離された瞬間か
    static bool IsKeyReleased(int keyCode);

    // 指定マウスボタンが現在押されているか
    static bool IsMouseButtonDown(int mouseButtonCode);
    // 指定マウスボタンがこのフレームで押された瞬間か
    static bool IsMouseButtonPressed(int mouseButtonCode);
    // 指定マウスボタンがこのフレームで離された瞬間か
    static bool IsMouseButtonReleased(int mouseButtonCode);

    // マウスホイールの回転量を取得する
    static int GetMouseWheelScroll();
    // マウスカーソルのX座標を取得する
    static int GetCursorX();
    // マウスカーソルのY座標を取得する
    static int GetCursorY();
    // マウスカーソルの座標をポインタ経由で取得する
    static void GetCursorPosition(int* outX, int* outY);
};