#include "render/EditorRenderer.h"
#include "render/ImageManager.h"
#include "editor/EditorState.h"
#include "app/Camera.h"
#include "app/Config.h"
#include "map/Map.h"
#include "DxLib.h"
#include <cmath>
#include <map>
#include <tuple>

// チャンクキャッシュ描画（Init/Cleanup/UpdateChunk/DrawLayer/Draw）。
// オーバーレイ描画は EditorRendererOverlay.cpp、ミニマップは EditorRendererMinimap.cpp。
// --- 静的メンバー変数の実体定義 ---
int EditorRenderer::m_minimapTexture = -1;
int EditorRenderer::m_minimapUpdateCooldown = 0;
int EditorRenderer::m_fontHandle = -1;
std::map<std::tuple<int, int, int>, int> EditorRenderer::m_chunkTextures;

void EditorRenderer::Init() {
    if (m_fontHandle == -1) {
        m_fontHandle = CreateFontToHandle(NULL, 16, 2, DX_FONTTYPE_EDGE);
    }
}

void EditorRenderer::Cleanup() {
    if (m_minimapTexture != -1) {
        DeleteGraph(m_minimapTexture);
        m_minimapTexture = -1;
    }
    if (m_fontHandle != -1) {
        DeleteFontToHandle(m_fontHandle);
        m_fontHandle = -1;
    }
    // 全てのチャンクテクスチャを解放
    for (auto& pair : m_chunkTextures) {
        DeleteGraph(pair.second);
    }
    m_chunkTextures.clear();
}

// 指定されたチャンクのテクスチャを(再)生成する
void EditorRenderer::UpdateChunk(int layer, int cx, int cy, int gridSize) {
    int chunkSize = Map::GetChunkSize();
    int pixelSize = chunkSize * gridSize;

    auto key = std::make_tuple(layer, cx, cy);

    // ハンドルが存在しない場合のみ新規作成
    if (m_chunkTextures.find(key) == m_chunkTextures.end()) {
        int handle = MakeScreen(pixelSize, pixelSize, TRUE); // 透過スクリーン
        if (handle == -1) return;
        m_chunkTextures[key] = handle;
    }

    int screenHandle = m_chunkTextures[key];
    int prevDrawScreen = GetDrawScreen();

    SetDrawScreen(screenHandle);
    ClearDrawScreen(); // 透明でクリア

    int startGridX = cx * chunkSize;
    int startGridY = cy * chunkSize;
    int endGridX = startGridX + chunkSize;
    int endGridY = startGridY + chunkSize;

    const auto& blockMap = Map::GetBlocksMap();
    auto layerIt = blockMap.find(layer);
    if (layerIt != blockMap.end()) {
        for (auto yIt = layerIt->second.lower_bound(startGridY);
            yIt != layerIt->second.end() && yIt->first < endGridY;
            ++yIt) {
            for (auto xIt = yIt->second.lower_bound(startGridX);
                xIt != yIt->second.end() && xIt->first < endGridX;
                ++xIt) {
                const auto& block = xIt->second;

                if (block.spriteFilename.rfind("FLAG:", 0) == 0) continue;

                // [修正] ImageManager::Draw を使用（アトラス対応）
                // 座標はチャンク内相対座標に変換
                float drawX = static_cast<float>((block.gridX - startGridX) * gridSize);
                float drawY = static_cast<float>((block.gridY - startGridY) * gridSize);

                ImageManager::Draw(drawX, drawY, block.spriteFilename, true, false);
            }
        }
    }

    SetDrawScreen(prevDrawScreen);
}

// [追加] テクスチャ生成が間に合わない場合の直接描画フォールバック
void EditorRenderer::DrawChunkDirectly(int layer, int cx, int cy, int gridSize) {
    int chunkSize = Map::GetChunkSize();
    int startGridX = cx * chunkSize;
    int startGridY = cy * chunkSize;
    int endGridX = startGridX + chunkSize;
    int endGridY = startGridY + chunkSize;

    double zoom = Camera::GetZoom();
    int drawSize = static_cast<int>(gridSize * zoom) + 1; // 隙間防止用+1

    const auto& blockMap = Map::GetBlocksMap();
    auto layerIt = blockMap.find(layer);
    if (layerIt != blockMap.end()) {
        for (auto yIt = layerIt->second.lower_bound(startGridY);
            yIt != layerIt->second.end() && yIt->first < endGridY;
            ++yIt) {
            for (auto xIt = yIt->second.lower_bound(startGridX);
                xIt != yIt->second.end() && xIt->first < endGridX;
                ++xIt) {
                const auto& block = xIt->second;

                if (block.spriteFilename.rfind("FLAG:", 0) == 0) continue;

                double worldX = static_cast<double>(block.gridX * gridSize);
                double worldY = static_cast<double>(block.gridY * gridSize);

                int screenX, screenY;
                Camera::WorldToScreen(worldX, worldY, &screenX, &screenY);

                // 画面外簡易判定 (描画負荷軽減)
                if (screenX + drawSize < 0 || screenX > Config::GetWindowWidth() ||
                    screenY + drawSize < 0 || screenY > Config::GetWindowHeight()) {
                    continue;
                }

                ImageManager::DrawExtend(
                    static_cast<float>(screenX), static_cast<float>(screenY),
                    static_cast<float>(screenX + drawSize), static_cast<float>(screenY + drawSize),
                    block.spriteFilename, true, false
                );
            }
        }
    }
}

// レイヤーを描画する（チャンクを使用）
void EditorRenderer::DrawLayer(int layerIndex, int screenWidth, int screenHeight, int gridSize, float alpha) {
    // 1フレームあたりのチャンク更新（MakeScreen含む）の上限数
    // 高速移動時にMakeScreenが大量発生して重くなるのを防ぐ
    int updatesThisFrame = 0;
    const int MAX_UPDATES_PER_FRAME = 2;

    // 汚れているチャンクを更新
    auto dirty = Map::RetrieveDirtyChunks();
    for (const auto& d : dirty) {
        UpdateChunk(std::get<0>(d), std::get<1>(d), std::get<2>(d), gridSize);
        updatesThisFrame++;
    }

    double worldLeft, worldTop, worldRight, worldBottom;
    Camera::ScreenToWorld(0, 0, &worldLeft, &worldTop);
    Camera::ScreenToWorld(screenWidth, screenHeight, &worldRight, &worldBottom);

    int chunkSize = Map::GetChunkSize();
    int pixelSize = chunkSize * gridSize;

    int startCX = static_cast<int>(floor(worldLeft / pixelSize));
    int startCY = static_cast<int>(floor(worldTop / pixelSize));
    int endCX = static_cast<int>(ceil(worldRight / pixelSize));
    int endCY = static_cast<int>(ceil(worldBottom / pixelSize));

    if (alpha < 1.0f) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(alpha * 255));
    }

    double zoom = Camera::GetZoom();

    for (int cy = startCY; cy <= endCY; ++cy) {
        for (int cx = startCX; cx <= endCX; ++cx) {
            auto key = std::make_tuple(layerIndex, cx, cy);
            bool hasTexture = (m_chunkTextures.find(key) != m_chunkTextures.end());

            if (!hasTexture) {
                // テクスチャが無い場合、更新予算内なら作成する
                if (updatesThisFrame < MAX_UPDATES_PER_FRAME) {
                    UpdateChunk(layerIndex, cx, cy, gridSize);
                    updatesThisFrame++;
                    hasTexture = true;
                }
            }

            if (hasTexture) {
                // ここは MakeScreen で作ったハンドルなので、そのままDxLib関数で描画
                int handle = m_chunkTextures[key];

                double chunkWorldX = static_cast<double>(cx * pixelSize);
                double chunkWorldY = static_cast<double>(cy * pixelSize);

                int screenX, screenY;
                Camera::WorldToScreen(chunkWorldX, chunkWorldY, &screenX, &screenY);

                DrawExtendGraph(
                    screenX, screenY,
                    screenX + static_cast<int>(pixelSize * zoom) + 1,
                    screenY + static_cast<int>(pixelSize * zoom) + 1,
                    handle, TRUE
                );
            }
            else {
                // 更新予算オーバーの場合は直接描画（低速だがスパイクしない）
                DrawChunkDirectly(layerIndex, cx, cy, gridSize);
            }
        }
    }

    if (alpha < 1.0f) {
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

void EditorRenderer::Draw(int screenWidth, int screenHeight, int gridSize, const EditorState& state) {
    if (m_fontHandle == -1) Init();

    DrawGrid(screenWidth, screenHeight, gridSize, state);

    int currentLayer = state.currentLayer;

    // レイヤー描画
    for (int l = 0; l < 4; ++l) {
        float alpha = (l == currentLayer) ? 1.0f : (80.0f / 255.0f);
        DrawLayer(l, screenWidth, screenHeight, gridSize, alpha);
    }

    DrawFlags(gridSize, state);
    DrawCursorHighlight(screenWidth, screenHeight, gridSize, state);
    DrawSelectionRectangle(gridSize, state);
    DrawMovingBlocksPreview(gridSize, state);
    DrawSizeIndicator(screenWidth, screenHeight, gridSize, state);
    DrawSelectionPreview(gridSize, state);
    DrawMinimap(screenWidth, screenHeight, gridSize, state);
}
