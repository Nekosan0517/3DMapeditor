#include "editor/EditorState.h"
#include "render/AssetCatalog.h"
#include <algorithm>

/**
 * @brief EditorStateのコンストラクタ。Init()を呼び出します。
 */
EditorState::EditorState() {
    Init();
}

/**
 * @brief エディタの状態をすべて初期値にリセットします。
 */
void EditorState::Init() {
    currentTileMode = TileMode::Map;
    selectableSpriteFiles = AssetCatalog::GetMapImageFiles();
    selectedSpriteIndex = selectableSpriteFiles.empty() ? -1 : 0;
    currentLayer = 0;
    isGridVisible = true;
    minimapZoom = 1.0f;
    nextFlagNumber = 0; // [追加]
    clipboard.clear();
    stagedBlocksForPreview.clear();
    ClearSelection();
}

/**
 * @brief 選択範囲に関する状態をクリアします。
 */
void EditorState::ClearSelection() {
    selectionRectWorldX1 = 0.0;
    selectionRectWorldY1 = 0.0;
    selectionRectWorldX2 = 0.0;
    selectionRectWorldY2 = 0.0;
    isSelecting = false;
    isMovingSelection = false;
    movingBlocksOriginalPositions.clear();
    stagedBlocksForPreview.clear();
}