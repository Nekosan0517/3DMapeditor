#pragma once
#include "map/Map.h"
#include <string>
#include <vector>

/**
 * @brief エディタの現在の状態を一元管理するクラス（データ構造）。
 */
class EditorState {
public:
    // [修正] Flagモードを追加
    enum class TileMode {
        Map,
        Enemy,
        Player,
        Flag
    };

    // --- 状態変数 ---
    std::vector<std::string> selectableSpriteFiles;
    int selectedSpriteIndex = 0;
    int currentLayer = 0;
    bool isGridVisible = true;
    TileMode currentTileMode = TileMode::Map;
    float minimapZoom = 1.0f;

    // [追加] フラッグモード用の状態
    int nextFlagNumber = 0;

    // 範囲選択・移動に関する状態
    bool isSelecting = false;
    bool isMovingSelection = false;

    double selectionRectWorldX1 = 0.0, selectionRectWorldY1 = 0.0;
    double selectionRectWorldX2 = 0.0, selectionRectWorldY2 = 0.0;
    int moveDragStartGridX = 0;
    int moveDragStartGridY = 0;
    std::vector<BlockData> movingBlocksOriginalPositions;
    std::vector<BlockData> clipboard;
    std::vector<BlockData> stagedBlocksForPreview;

    // --- 長押し操作の重複防止用 ---
    int lastPlaceGridX = -1;
    int lastPlaceGridY = -1;
    int lastDeleteGridX = -1;
    int lastDeleteGridY = -1;

public:
    EditorState();
    void Init();
    void ClearSelection();

    bool HasSelection() const {
        return selectionRectWorldX1 != selectionRectWorldX2 || selectionRectWorldY1 != selectionRectWorldY2;
    }
};