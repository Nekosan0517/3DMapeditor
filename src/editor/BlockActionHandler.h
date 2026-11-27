#pragma once
#include "map/Map.h"
#include <vector>

class EditorState;

/**
 * @brief エディタのマウス操作に応じたアクション（ブロック配置・削除・移動など）を処理する静的クラス。
 */
class BlockActionHandler {
private:
    // --- ヘルパー関数 ---
    // 指定したワールド座標が「グリッドにスナップされた」選択範囲内にあるか判定
    static bool IsPointInSelectionRect(double worldX, double worldY, int gridSize, const EditorState& state);
    // 指定したブロックが「グリッドにスナップされた」選択範囲内にあるか判定
    static bool IsBlockInSelectionRect(const BlockData& block, int gridSize, const EditorState& state);

public:
    // 現在の選択範囲に含まれる全てのブロックのリストを取得
    static std::vector<BlockData> GetSelectedBlocks(int gridSize, const EditorState& state);

    // マウス入力を処理し、必要に応じてコマンドを発行する
    static void HandleMouseInput(int gridSize, int screenWidth, int screenHeight, EditorState& state);
};