#pragma once
#include <map>
#include <tuple>

class EditorState;

class EditorRenderer {
public:
    static void Init();
    // [変更] Draw関数からバッチ描画機能を削除し、レイヤー単位の描画へ移行
    static void Draw(int screenWidth, int screenHeight, int gridSize, const EditorState& state);

    // [追加] 指定レイヤーを描画する関数
    static void DrawLayer(int layerIndex, int screenWidth, int screenHeight, int gridSize, float alpha);

    static void Cleanup();

private:
    static int m_minimapTexture;
    static int m_minimapUpdateCooldown;
    static int m_fontHandle;

    // [追加] チャンクテクスチャのキャッシュ
    // Key: <layer, chunkX, chunkY>, Value: GraphHandle
    static std::map<std::tuple<int, int, int>, int> m_chunkTextures;

    // [追加] 特定のチャンクのテクスチャを生成・更新する
    static void UpdateChunk(int layer, int cx, int cy, int gridSize);

    // [追加] テクスチャ生成が間に合わない場合の直接描画フォールバック
    static void DrawChunkDirectly(int layer, int cx, int cy, int gridSize);

    static void DrawGrid(int screenWidth, int screenHeight, int gridSize, const EditorState& state);
    static void DrawCursorHighlight(int screenWidth, int screenHeight, int gridSize, const EditorState& state);
    static void DrawSelectionRectangle(int gridSize, const EditorState& state);
    static void DrawMovingBlocksPreview(int gridSize, const EditorState& state);
    static void DrawSizeIndicator(int screenWidth, int screenHeight, int gridSize, const EditorState& state);
    static void DrawSelectionPreview(int gridSize, const EditorState& state);
    static void DrawFlags(int gridSize, const EditorState& state);
    static void DrawMinimap(int screenWidth, int screenHeight, int gridSize, const EditorState& state);
    static void GenerateMinimapTexture(int gridSize, const EditorState& state);
};
