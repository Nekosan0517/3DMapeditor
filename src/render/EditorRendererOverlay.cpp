#include "render/EditorRenderer.h"
#include "render/AssetCatalog.h"
#include "render/ImageManager.h"
#include "editor/EditorState.h"
#include "app/Camera.h"
#include "app/Config.h"
#include "app/InputManager.h"
#include "map/Map.h"
#include "DxLib.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>

// EditorRenderer のオーバーレイ描画（フラグ・グリッド・カーソル・選択範囲・移動/貼付プレビュー・サイズ表示）
void EditorRenderer::DrawFlags(int gridSize, const EditorState& state) {
    if (m_fontHandle == -1) return;

    // [修正] アトラスからフラグ画像の矩形があるか確認
    if (ImageManager::GetImageRect(AssetCatalog::GetFlagImageFile()) == nullptr) return;

    unsigned int textColor = GetColor(255, 255, 255);

    int screenWidth = Config::GetWindowWidth();
    int screenHeight = Config::GetWindowHeight();
    double worldLeft, worldTop, worldRight, worldBottom;
    Camera::ScreenToWorld(0, 0, &worldLeft, &worldTop);
    Camera::ScreenToWorld(screenWidth, screenHeight, &worldRight, &worldBottom);

    int startGridX = static_cast<int>(floor(worldLeft / gridSize)) - 1;
    int endGridX = static_cast<int>(ceil(worldRight / gridSize)) + 1;
    int startGridY = static_cast<int>(floor(worldTop / gridSize)) - 1;
    int endGridY = static_cast<int>(ceil(worldBottom / gridSize)) + 1;

    static std::vector<std::tuple<int, int, std::string>> flagsToDraw;
    flagsToDraw.clear();

    const auto& blockMap = Map::GetBlocksMap();
    for (const auto& layerPair : blockMap) {
        for (auto y_it = layerPair.second.lower_bound(startGridY);
            y_it != layerPair.second.end() && y_it->first <= endGridY;
            ++y_it) {
            for (auto x_it = y_it->second.lower_bound(startGridX);
                x_it != y_it->second.end() && x_it->first <= endGridX;
                ++x_it) {
                const auto& block = x_it->second;
                if (block.spriteFilename.rfind("FLAG:", 0) == 0) {
                    double worldX = static_cast<double>(block.gridX * gridSize);
                    double worldY = static_cast<double>(block.gridY * gridSize);
                    int screenX, screenY;
                    Camera::WorldToScreen(worldX, worldY, &screenX, &screenY);
                    std::string numStr = block.spriteFilename.substr(5);
                    flagsToDraw.emplace_back(screenX, screenY, numStr);
                }
            }
        }
    }

    float zoomedGridSize = gridSize * static_cast<float>(Camera::GetZoom());
    for (const auto& flag : flagsToDraw) {
        int screenX = std::get<0>(flag);
        int screenY = std::get<1>(flag);
        const std::string& numStr = std::get<2>(flag);

        // [修正] ImageManager::DrawExtend を使用（拡大縮小が必要なため）
        // Camera::WorldToScreen ですでにズーム等は考慮されているが、
        // オリジナルのコードでは DrawGraph でなく DrawExtendGraph を使って描画していたため
        // ここでも DrawExtend を使う。ただしオリジナルは ImageManager::Draw(..., flagHandle, ...) で
        // 等倍描画だった可能性もあるが、フラグのアイコンサイズをグリッドに合わせる意図があるならExtend
        // ここでは単純に Draw で描画（アトラス化以前のコードを見る限り Draw だった）
        // と思いきや、前のコードは ImageManager::Draw でした。
        // ImageManager::Draw は内部で DrawGraph。
        // ここではシンプルに Draw を呼び出します。
        ImageManager::Draw(static_cast<float>(screenX), static_cast<float>(screenY), AssetCatalog::GetFlagImageFile(), true, false);

        int textWidth = GetDrawStringWidthToHandle(numStr.c_str(), (int)numStr.length(), m_fontHandle);
        int drawX = screenX + static_cast<int>(zoomedGridSize) - textWidth - 2;
        int drawY = screenY + 2;
        DrawStringToHandle(drawX, drawY, numStr.c_str(), textColor, m_fontHandle);
    }
}

void EditorRenderer::DrawGrid(int screenWidth, int screenHeight, int gridSize, const EditorState& state) {
    // 変更なし（DrawLineAA使用のため）
    if (!state.isGridVisible) return;

    int bgR, bgG, bgB;
    GetBackgroundColor(&bgR, &bgG, &bgB);
    double luminance = (0.299 * bgR) + (0.587 * bgG) + (0.114 * bgB);

    unsigned int gridColor = (luminance < 140.0) ? GetColor(120, 120, 120) : GetColor(50, 50, 50);

    float zoom = static_cast<float>(Camera::GetZoom());
    float thickness = (std::clamp)(zoom * 0.8f, 0.2f, 2.0f);
    int alpha = static_cast<int>((std::clamp)(150.0f * zoom, 40.0f, 150.0f));

    double worldLeft, worldTop, worldRight, worldBottom;
    Camera::ScreenToWorld(0, 0, &worldLeft, &worldTop);
    Camera::ScreenToWorld(screenWidth, screenHeight, &worldRight, &worldBottom);

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);

    int startCol = static_cast<int>(floor(worldLeft / gridSize));
    int endCol = static_cast<int>(ceil(worldRight / gridSize));

    for (int col = startCol; col <= endCol; ++col) {
        int screenX_int, dummyY_int;
        Camera::WorldToScreen(static_cast<double>(col * gridSize), worldTop, &screenX_int, &dummyY_int);
        DrawLineAA(static_cast<float>(screenX_int), 0.0f, static_cast<float>(screenX_int), static_cast<float>(screenHeight), gridColor, thickness);
    }

    int startRow = static_cast<int>(floor(worldTop / gridSize));
    int endRow = static_cast<int>(ceil(worldBottom / gridSize));
    for (int row = startRow; row <= endRow; ++row) {
        int screenY_int, dummyX_int;
        Camera::WorldToScreen(worldLeft, static_cast<double>(row * gridSize), &dummyX_int, &screenY_int);
        DrawLineAA(0.0f, static_cast<float>(screenY_int), static_cast<float>(screenWidth), static_cast<float>(screenY_int), gridColor, thickness);
    }

    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void EditorRenderer::DrawCursorHighlight(int screenWidth, int screenHeight, int gridSize, const EditorState& state) {
    int mouseX = InputManager::GetCursorX();
    int mouseY = InputManager::GetCursorY();
    if (mouseX < 0 || mouseX >= screenWidth || mouseY < 0 || mouseY >= screenHeight) return;

    double worldMouseX, worldMouseY;
    Camera::ScreenToWorld(mouseX, mouseY, &worldMouseX, &worldMouseY);
    int gridX = static_cast<int>(floor(worldMouseX / gridSize));
    int gridY = static_cast<int>(floor(worldMouseY / gridSize));

    int screenX1, screenY1, screenX2, screenY2;
    Camera::WorldToScreen(static_cast<double>(gridX * gridSize), static_cast<double>(gridY * gridSize), &screenX1, &screenY1);
    Camera::WorldToScreen(static_cast<double>((gridX + 1) * gridSize), static_cast<double>((gridY + 1) * gridSize), &screenX2, &screenY2);

    if (!state.isSelecting && !state.isMovingSelection && !state.HasSelection() && state.selectedSpriteIndex != -1) {
        // [修正] ImageManager::DrawExtend を使用してカーソル位置に合わせてプレビュー
        std::string filename = state.selectableSpriteFiles[state.selectedSpriteIndex];
        ImageManager::DrawExtend(
            static_cast<float>(screenX1), static_cast<float>(screenY1),
            static_cast<float>(screenX2), static_cast<float>(screenY2),
            filename, true, false);
    }
    DrawBox(screenX1, screenY1, screenX2, screenY2, GetColor(200, 200, 200), FALSE);
}

void EditorRenderer::DrawSelectionRectangle(int gridSize, const EditorState& state) {
    // 変更なし（DrawBox使用のため）
    if (!state.isSelecting && !state.HasSelection()) return;

    double rectX1 = state.selectionRectWorldX1, rectY1 = state.selectionRectWorldY1;
    double rectX2 = state.selectionRectWorldX2, rectY2 = state.selectionRectWorldY2;

    if (state.isMovingSelection) {
        int mouseX = InputManager::GetCursorX(), mouseY = InputManager::GetCursorY();
        double worldMouseX, worldMouseY;
        Camera::ScreenToWorld(mouseX, mouseY, &worldMouseX, &worldMouseY);
        int gridMouseX = static_cast<int>(floor(worldMouseX / gridSize));
        int gridMouseY = static_cast<int>(floor(worldMouseY / gridSize));
        int gridDeltaX = gridMouseX - state.moveDragStartGridX;
        int gridDeltaY = gridMouseY - state.moveDragStartGridY;
        rectX1 += static_cast<double>(gridDeltaX * gridSize);
        rectY1 += static_cast<double>(gridDeltaY * gridSize);
        rectX2 += static_cast<double>(gridDeltaX * gridSize);
        rectY2 += static_cast<double>(gridDeltaY * gridSize);
    }

    int gridX1 = static_cast<int>(floor(rectX1 / gridSize));
    int gridY1 = static_cast<int>(floor(rectY1 / gridSize));
    int gridX2 = static_cast<int>(floor(rectX2 / gridSize));
    int gridY2 = static_cast<int>(floor(rectY2 / gridSize));
    int minGridX = (std::min)(gridX1, gridX2);
    int minGridY = (std::min)(gridY1, gridY2);
    int maxGridX = (std::max)(gridX1, gridX2);
    int maxGridY = (std::max)(gridY1, gridY2);
    double drawWorldX1 = static_cast<double>(minGridX * gridSize);
    double drawWorldY1 = static_cast<double>(minGridY * gridSize);
    double drawWorldX2 = static_cast<double>((maxGridX + 1) * gridSize);
    double drawWorldY2 = static_cast<double>((maxGridY + 1) * gridSize);

    int screenRectX1, screenRectY1, screenRectX2, screenRectY2;
    Camera::WorldToScreen(drawWorldX1, drawWorldY1, &screenRectX1, &screenRectY1);
    Camera::WorldToScreen(drawWorldX2, drawWorldY2, &screenRectX2, &screenRectY2);

    unsigned int selectionColor = GetColor(0, 120, 255);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 80);
    DrawBox(screenRectX1, screenRectY1, screenRectX2, screenRectY2, selectionColor, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
    DrawBox(screenRectX1, screenRectY1, screenRectX2, screenRectY2, selectionColor, FALSE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void EditorRenderer::DrawMovingBlocksPreview(int gridSize, const EditorState& state) {
    if (!state.isMovingSelection) return;

    int mouseX = InputManager::GetCursorX(), mouseY = InputManager::GetCursorY();
    double worldMouseX, worldMouseY;
    Camera::ScreenToWorld(mouseX, mouseY, &worldMouseX, &worldMouseY);
    int gridMouseX = static_cast<int>(floor(worldMouseX / gridSize));
    int gridMouseY = static_cast<int>(floor(worldMouseY / gridSize));
    int gridDeltaX = gridMouseX - state.moveDragStartGridX;
    int gridDeltaY = gridMouseY - state.moveDragStartGridY;

    std::map<std::string, std::vector<std::pair<int, int>>> batchDrawData;

    for (const auto& block : state.movingBlocksOriginalPositions) {
        double previewWorldX = static_cast<double>((block.gridX + gridDeltaX) * gridSize);
        double previewWorldY = static_cast<double>((block.gridY + gridDeltaY) * gridSize);
        int screenX, screenY;
        Camera::WorldToScreen(previewWorldX, previewWorldY, &screenX, &screenY);
        batchDrawData[block.spriteFilename].emplace_back(screenX, screenY);
    }

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 128);
    // [修正] バッチループをファイル名ベースに変更
    for (const auto& batch : batchDrawData) {
        // 画像が存在しない場合はスキップ
        if (ImageManager::GetImageRect(batch.first) == nullptr) continue;

        for (const auto& pos : batch.second) {
            ImageManager::Draw(static_cast<float>(pos.first), static_cast<float>(pos.second),
                batch.first, TRUE, false);
        }
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void EditorRenderer::DrawSizeIndicator(int screenWidth, int screenHeight, int gridSize, const EditorState& state) {
    // 変更なし
    bool altPressed = InputManager::IsKeyDown(KEY_INPUT_LALT) || InputManager::IsKeyDown(KEY_INPUT_RALT);
    bool ctrlPressed = InputManager::IsKeyDown(KEY_INPUT_LCONTROL) || InputManager::IsKeyDown(KEY_INPUT_RCONTROL);

    if ((altPressed && state.HasSelection()) || (ctrlPressed && state.isSelecting)) {
        if (gridSize <= 0) return;

        double worldX1 = state.selectionRectWorldX1;
        double worldY1 = state.selectionRectWorldY1;
        double worldX2 = state.selectionRectWorldX2;
        double worldY2 = state.selectionRectWorldY2;

        int gridX1 = static_cast<int>(floor(worldX1 / gridSize));
        int gridY1 = static_cast<int>(floor(worldY1 / gridSize));
        int gridX2 = static_cast<int>(floor(worldX2 / gridSize));
        int gridY2 = static_cast<int>(floor(worldY2 / gridSize));

        int blocksX = std::abs(gridX2 - gridX1) + 1;
        int blocksY = std::abs(gridY2 - gridY1) + 1;

        // char に変更し、sprintf_s と標準のフォーマット文字列を使用
        char buffer[64];
        sprintf_s(buffer, sizeof(buffer), "%d x %d", blocksX, blocksY);

        int mouseX = InputManager::GetCursorX(), mouseY = InputManager::GetCursorY();
        // wcslen から strlen に変更
        int textWidth = GetDrawStringWidth(buffer, (int)strlen(buffer));
        int drawX = mouseX + 20;
        int drawY = mouseY + 20;

        if (drawX + textWidth > screenWidth) drawX = mouseX - textWidth - 20;
        if (drawY + 18 > screenHeight) drawY = mouseY - 18 - 20;

        unsigned int textColor = GetColor(255, 255, 255);
        unsigned int bgColor = GetColor(0, 0, 0);
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 180);
        DrawBox(drawX - 4, drawY - 2, drawX + textWidth + 4, drawY + 18, bgColor, TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        // L"%s" を "%s" に変更
        DrawFormatString(drawX, drawY, textColor, "%s", buffer);
    }
}

void EditorRenderer::DrawSelectionPreview(int gridSize, const EditorState& state) {
    if (state.stagedBlocksForPreview.empty()) {
        return;
    }

    std::map<std::string, std::vector<std::pair<int, int>>> batchDrawData;

    for (const auto& block : state.stagedBlocksForPreview) {
        double worldX = static_cast<double>(block.gridX * gridSize);
        double worldY = static_cast<double>(block.gridY * gridSize);
        int screenX, screenY;
        Camera::WorldToScreen(worldX, worldY, &screenX, &screenY);
        batchDrawData[block.spriteFilename].emplace_back(screenX, screenY);
    }

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 180);
    // [修正] バッチループをファイル名ベースに変更
    for (const auto& batch : batchDrawData) {
        if (ImageManager::GetImageRect(batch.first) == nullptr) continue;

        for (const auto& pos : batch.second) {
            ImageManager::Draw(static_cast<float>(pos.first), static_cast<float>(pos.second),
                batch.first, true, false);
        }
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}
