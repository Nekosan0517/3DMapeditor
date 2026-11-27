#pragma once
#include "editor/EditorState.h"

/**
 * @brief マップ編集機能全体を統括するファサード（窓口）となる静的クラス。
 */
class Edit {
public:
    static constexpr int MAX_LAYERS = 4;
    static void Init();
    static void Update(int gridSize, int screenWidth, int screenHeight);

    // [追加] フラッグの番号を整理・更新する
    static void ReorganizeFlags();
    static void UpdateNextFlagNumber();

    static int GetCurrentLayer();
    static bool IsGridVisible();
    static const EditorState& GetState();

private:
    static EditorState m_state;
    static void HandleGeneralInput(int gridSize);
    static void SwitchTileMode(EditorState::TileMode newMode);
    static void HandleCopy(int gridSize);
    static void HandleCut(int gridSize);
    static void HandlePaste(int gridSize);
    static void HandleBulkSpriteChange(int gridSize);
};