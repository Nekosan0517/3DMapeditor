#include "render/EditorRenderer.h"
#include "render/AssetCatalog.h"
#include "render/ImageManager.h"
#include "editor/EditorState.h"
#include "app/Camera.h"
#include "map/Map.h"
#include "DxLib.h"
#include <algorithm>
#include <climits>
#include <string>

// EditorRenderer のミニマップ生成・描画
void EditorRenderer::GenerateMinimapTexture(int gridSize, const EditorState& state) {
    if (m_minimapTexture != -1) {
        DeleteGraph(m_minimapTexture);
        m_minimapTexture = -1;
    }

    const auto& blockMap = Map::GetBlocksMap();
    if (blockMap.empty()) return;

    int minGridX = INT_MAX, maxGridX = INT_MIN;
    int minGridY = INT_MAX, maxGridY = INT_MIN;

    for (const auto& layer_pair : blockMap) {
        for (const auto& y_pair : layer_pair.second) {
            if (!y_pair.second.empty()) {
                minGridY = (std::min)(minGridY, y_pair.first);
                maxGridY = (std::max)(maxGridY, y_pair.first);

                auto x_min = y_pair.second.begin();
                auto x_max = y_pair.second.rbegin();
                minGridX = (std::min)(minGridX, x_min->first);
                maxGridX = (std::max)(maxGridX, x_max->first);
            }
        }
    }

    if (minGridX > maxGridX || minGridY > maxGridY) return;

    Map::SetMinimapInfo(minGridX, minGridY, maxGridX, maxGridY);

    int mapGridWidth = maxGridX - minGridX + 1;
    int mapGridHeight = maxGridY - minGridY + 1;
    if (mapGridWidth <= 0 || mapGridHeight <= 0) return;

    const int MAX_TEXTURE_SIZE = 4096;

    int renderTargetWidth = mapGridWidth * gridSize;
    int renderTargetHeight = mapGridHeight * gridSize;

    float scaleX = 1.0f;
    float scaleY = 1.0f;

    if (renderTargetWidth > MAX_TEXTURE_SIZE) {
        scaleX = static_cast<float>(MAX_TEXTURE_SIZE) / static_cast<float>(renderTargetWidth);
        renderTargetWidth = MAX_TEXTURE_SIZE;
    }
    if (renderTargetHeight > MAX_TEXTURE_SIZE) {
        scaleY = static_cast<float>(MAX_TEXTURE_SIZE) / static_cast<float>(renderTargetHeight);
        renderTargetHeight = MAX_TEXTURE_SIZE;
    }

    float scale = (std::min)(scaleX, scaleY);
    renderTargetWidth = static_cast<int>(mapGridWidth * gridSize * scale);
    renderTargetHeight = static_cast<int>(mapGridHeight * gridSize * scale);

    if (renderTargetWidth < 1) renderTargetWidth = 1;
    if (renderTargetHeight < 1) renderTargetHeight = 1;

    m_minimapTexture = MakeScreen(renderTargetWidth, renderTargetHeight, TRUE);
    if (m_minimapTexture == -1) return;

    int prevDrawScreen = GetDrawScreen();
    SetDrawScreen(m_minimapTexture);
    ClearDrawScreen();

    float scaledGridSize = gridSize * scale;

    for (const auto& layer_pair : blockMap) {
        for (const auto& y_pair : layer_pair.second) {
            for (const auto& x_pair : y_pair.second) {
                const auto& block = x_pair.second;
                float drawX = (block.gridX - minGridX) * scaledGridSize;
                float drawY = (block.gridY - minGridY) * scaledGridSize;

                std::string filenameToDraw;
                if (block.spriteFilename.rfind("FLAG:", 0) == 0) {
                    filenameToDraw = AssetCatalog::GetFlagImageFile();
                }
                else {
                    filenameToDraw = block.spriteFilename;
                }

                // [修正] ImageManager::DrawExtend を使用（アトラス対応）
                // 座標は縮小マップ上のものを使用
                ImageManager::DrawExtend(
                    drawX, drawY,
                    drawX + scaledGridSize, drawY + scaledGridSize,
                    filenameToDraw, FALSE, false
                );
            }
        }
    }

    SetDrawScreen(prevDrawScreen);
}

void EditorRenderer::DrawMinimap(int screenWidth, int screenHeight, int gridSize, const EditorState& state) {
    // 変更なし（DrawExtendGraph使用だが、これは生成済みminimapTextureを描画するだけなのでOK）
    if (Map::IsDirty()) {
        m_minimapUpdateCooldown = 15;
        Map::ClearDirtyFlag();
    }

    if (m_minimapUpdateCooldown > 0) {
        m_minimapUpdateCooldown--;
        if (m_minimapUpdateCooldown == 1) {
            GenerateMinimapTexture(gridSize, state);
        }
    }

    if (m_minimapTexture == -1) {
        return;
    }

    int minimapTexWidth, minimapTexHeight;
    GetGraphSize(m_minimapTexture, &minimapTexWidth, &minimapTexHeight);
    if (minimapTexWidth == 0 || minimapTexHeight == 0) return;

    float minimapBaseWidth = 200.0f;
    float aspect = static_cast<float>(minimapTexHeight) / static_cast<float>(minimapTexWidth);
    float minimapWidth = minimapBaseWidth * state.minimapZoom;
    float minimapHeight = minimapBaseWidth * aspect * state.minimapZoom;
    int drawPosX = screenWidth - static_cast<int>(minimapWidth) - 10;
    int drawPosY = 10;

    DrawExtendGraph(drawPosX, drawPosY, drawPosX + static_cast<int>(minimapWidth), drawPosY + static_cast<int>(minimapHeight), m_minimapTexture, FALSE);
    DrawBox(drawPosX, drawPosY, drawPosX + static_cast<int>(minimapWidth), drawPosY + static_cast<int>(minimapHeight), GetColor(255, 255, 255), FALSE);

    double camWorldX, camWorldY;
    int minGridX, minGridY, maxGridX, maxGridY;
    Map::GetMinimapInfo(&minGridX, &minGridY, &maxGridX, &maxGridY);

    Camera::ScreenToWorld(0, 0, &camWorldX, &camWorldY);
    double camWorldW = static_cast<double>(screenWidth) / Camera::GetZoom();
    double camWorldH = static_cast<double>(screenHeight) / Camera::GetZoom();

    double mapWorldWidth = (maxGridX - minGridX + 1) * gridSize;
    double mapWorldHeight = (maxGridY - minGridY + 1) * gridSize;

    double relCamX1 = (camWorldX - minGridX * gridSize) / mapWorldWidth;
    double relCamY1 = (camWorldY - minGridY * gridSize) / mapWorldHeight;
    double relCamX2 = ((camWorldX + camWorldW) - minGridX * gridSize) / mapWorldWidth;
    double relCamY2 = ((camWorldY + camWorldH) - minGridY * gridSize) / mapWorldHeight;

    float viewRectX1 = static_cast<float>(relCamX1) * minimapWidth + drawPosX;
    float viewRectY1 = static_cast<float>(relCamY1) * minimapHeight + drawPosY;
    float viewRectX2 = static_cast<float>(relCamX2) * minimapWidth + drawPosX;
    float viewRectY2 = static_cast<float>(relCamY2) * minimapHeight + drawPosY;

    DrawBoxAA(viewRectX1, viewRectY1, viewRectX2, viewRectY2, GetColor(255, 0, 0), FALSE);
}
