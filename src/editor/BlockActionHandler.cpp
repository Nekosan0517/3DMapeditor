#include "editor/BlockActionHandler.h"
#include "editor/EditorState.h"
#include "app/InputManager.h"
#include "app/Camera.h"
#include "map/Map.h"
#include "editor/HistoryManager.h"
#include "DxLib.h"
#include "editor/Command.h"
#include "editor/Edit.h" // Edit::UpdateNextFlagNumber()を呼ぶため
#include <cmath>
#include <algorithm>
#include <vector>

// --- private ヘルパー関数 (変更なし) ---
bool BlockActionHandler::IsPointInSelectionRect(double worldX, double worldY, int gridSize, const EditorState& state) {
    if (!state.HasSelection()) return false;
    double minWorldX = (std::min)(state.selectionRectWorldX1, state.selectionRectWorldX2);
    double maxWorldX = (std::max)(state.selectionRectWorldX1, state.selectionRectWorldX2);
    double minWorldY = (std::min)(state.selectionRectWorldY1, state.selectionRectWorldY2);
    double maxWorldY = (std::max)(state.selectionRectWorldY1, state.selectionRectWorldY2);
    return worldX >= minWorldX && worldX < maxWorldX && worldY >= minWorldY && worldY < maxWorldY;
}
bool BlockActionHandler::IsBlockInSelectionRect(const BlockData& block, int gridSize, const EditorState& state) {
    if (!state.HasSelection()) return false;
    int gridX1 = static_cast<int>(floor(state.selectionRectWorldX1 / gridSize));
    int gridY1 = static_cast<int>(floor(state.selectionRectWorldY1 / gridSize));
    int gridX2 = static_cast<int>(floor(state.selectionRectWorldX2 / gridSize));
    int gridY2 = static_cast<int>(floor(state.selectionRectWorldY2 / gridSize));
    int minGridX = (std::min)(gridX1, gridX2);
    int minGridY = (std::min)(gridY1, gridY2);
    int maxGridX = (std::max)(gridX1, gridX2);
    int maxGridY = (std::max)(gridY1, gridY2);
    return block.gridX >= minGridX && block.gridX <= maxGridX && block.gridY >= minGridY && block.gridY <= maxGridY;
}

std::vector<BlockData> BlockActionHandler::GetSelectedBlocks(int gridSize, const EditorState& state) {
    std::vector<BlockData> selectedBlocks;
    if (!state.HasSelection()) return selectedBlocks;
    
    // 選択範囲のグリッド座標を計算
    int gridX1 = static_cast<int>(floor(state.selectionRectWorldX1 / gridSize));
    int gridY1 = static_cast<int>(floor(state.selectionRectWorldY1 / gridSize));
    int gridX2 = static_cast<int>(floor(state.selectionRectWorldX2 / gridSize));
    int gridY2 = static_cast<int>(floor(state.selectionRectWorldY2 / gridSize));
    int minGridX = (std::min)(gridX1, gridX2);
    int minGridY = (std::min)(gridY1, gridY2);
    int maxGridX = (std::max)(gridX1, gridX2);
    int maxGridY = (std::max)(gridY1, gridY2);
    
    // 現在のレイヤーのみを対象に、範囲内のブロックを直接取得
    const auto& blockMap = Map::GetBlocksMap();
    auto layerIt = blockMap.find(state.currentLayer);
    if (layerIt != blockMap.end()) {
        // Y座標の範囲内のみを走査
        for (auto yIt = layerIt->second.lower_bound(minGridY); 
             yIt != layerIt->second.end() && yIt->first <= maxGridY; 
             ++yIt) {
            // X座標の範囲内のみを走査
            for (auto xIt = yIt->second.lower_bound(minGridX);
                 xIt != yIt->second.end() && xIt->first <= maxGridX;
                 ++xIt) {
                selectedBlocks.push_back(xIt->second);
            }
        }
    }
    
    return selectedBlocks;
}

// --- public メソッド ---
void BlockActionHandler::HandleMouseInput(int gridSize, int screenWidth, int screenHeight, EditorState& state) {
    int mouseX = InputManager::GetCursorX(), mouseY = InputManager::GetCursorY();
    double worldMouseX, worldMouseY;
    Camera::ScreenToWorld(mouseX, mouseY, &worldMouseX, &worldMouseY);
    int gridMouseX = static_cast<int>(floor(worldMouseX / gridSize));
    int gridMouseY = static_cast<int>(floor(worldMouseY / gridSize));
    bool isMouseOnScreen = (mouseX >= 0 && mouseX < screenWidth && mouseY >= 0 && mouseY < screenHeight);
    bool ctrlPressed = InputManager::IsKeyDown(KEY_INPUT_LCONTROL) || InputManager::IsKeyDown(KEY_INPUT_RCONTROL);
    bool leftMousePressed = InputManager::IsMouseButtonPressed(MOUSE_INPUT_LEFT);
    bool leftMouseDown = InputManager::IsMouseButtonDown(MOUSE_INPUT_LEFT);
    bool leftMouseReleased = InputManager::IsMouseButtonReleased(MOUSE_INPUT_LEFT);
    bool rightMousePressed = InputManager::IsMouseButtonPressed(MOUSE_INPUT_RIGHT);
    bool rightMouseDown = InputManager::IsMouseButtonDown(MOUSE_INPUT_RIGHT);
    bool rightMouseReleased = InputManager::IsMouseButtonReleased(MOUSE_INPUT_RIGHT);

    // [修正] モードに応じて処理を分岐
    if (state.currentTileMode == EditorState::TileMode::Flag) {
        // --- フラッグモードの処理 ---
        if (isMouseOnScreen && leftMouseDown) {
            if (gridMouseX != state.lastPlaceGridX || gridMouseY != state.lastPlaceGridY) {
                // 既に何かブロックがあれば削除リストに追加
                std::vector<BlockData> toRemove;
                if (auto overwrittenBlock = Map::GetBlockAt(gridMouseX, gridMouseY, state.currentLayer)) {
                    toRemove.push_back(*overwrittenBlock);
                }

                // 新しいフラッグブロックを作成
                std::string flagId = "FLAG:" + std::to_string(state.nextFlagNumber);
                BlockData newFlag = { gridMouseX, gridMouseY, flagId, state.currentLayer };
                auto toAdd = std::vector<BlockData>{ newFlag };

                HistoryManager::DoCommand(std::make_unique<ActionCommand>(toAdd, toRemove));
                Edit::UpdateNextFlagNumber();
                state.lastPlaceGridX = gridMouseX;
                state.lastPlaceGridY = gridMouseY;
            }
        }
        if (isMouseOnScreen && rightMouseDown) {
            if (gridMouseX != state.lastDeleteGridX || gridMouseY != state.lastDeleteGridY) {
                if (auto blockToRemove = Map::GetBlockAt(gridMouseX, gridMouseY, state.currentLayer)) {
                    // 削除対象がフラッグの場合のみ番号整理を行う
                    bool wasFlag = (blockToRemove->spriteFilename.rfind("FLAG:", 0) == 0);

                    auto toAdd = std::vector<BlockData>{};
                    auto toRemove = std::vector<BlockData>{ *blockToRemove };
                    HistoryManager::DoCommand(std::make_unique<ActionCommand>(toAdd, toRemove));

                    if (wasFlag) {
                        Edit::ReorganizeFlags();
                    }
                }
                state.lastDeleteGridX = gridMouseX;
                state.lastDeleteGridY = gridMouseY;
            }
        }
    }
    else {
        // --- 通常モード（ブロック、敵、プレイヤー）の処理 ---
        if (rightMousePressed && state.HasSelection() && !state.isMovingSelection) {
            std::vector<BlockData> blocksToRemove = GetSelectedBlocks(gridSize, state);
            if (!blocksToRemove.empty()) {
                auto added = std::vector<BlockData>{};
                HistoryManager::DoCommand(std::make_unique<ActionCommand>(added, blocksToRemove));
                state.ClearSelection();
            }
        }
        else if (isMouseOnScreen && rightMouseDown && !state.HasSelection()) {
            if (!ctrlPressed) {
                if (gridMouseX != state.lastDeleteGridX || gridMouseY != state.lastDeleteGridY) {
                    if (auto blockToRemove = Map::GetBlockAt(gridMouseX, gridMouseY, state.currentLayer)) {
                        auto added = std::vector<BlockData>{};
                        auto removed = std::vector<BlockData>{ *blockToRemove };
                        HistoryManager::DoCommand(std::make_unique<ActionCommand>(added, removed));
                    }
                    state.lastDeleteGridX = gridMouseX;
                    state.lastDeleteGridY = gridMouseY;
                }
            }
        }
        if (isMouseOnScreen && leftMousePressed) {
            if (state.HasSelection() && !state.stagedBlocksForPreview.empty()) {
                std::vector<BlockData> blocksToAdd = state.stagedBlocksForPreview;
                std::vector<BlockData> blocksToRemove;
                for (const auto& newBlock : blocksToAdd) {
                    if (auto overwrittenBlock = Map::GetBlockAt(newBlock.gridX, newBlock.gridY, newBlock.layer)) {
                        blocksToRemove.push_back(*overwrittenBlock);
                    }
                }
                HistoryManager::DoCommand(std::make_unique<ActionCommand>(blocksToAdd, blocksToRemove));
                state.stagedBlocksForPreview.clear();
            }
            else if (ctrlPressed) {
                if (IsPointInSelectionRect(worldMouseX, worldMouseY, gridSize, state)) {
                    state.isMovingSelection = true;
                    state.isSelecting = false;
                    state.moveDragStartGridX = gridMouseX;
                    state.moveDragStartGridY = gridMouseY;
                    state.movingBlocksOriginalPositions = GetSelectedBlocks(gridSize, state);
                }
                else {
                    state.ClearSelection();
                    state.isSelecting = true;
                    Camera::ScreenToWorld(mouseX, mouseY, &state.selectionRectWorldX1, &state.selectionRectWorldY1);
                    state.selectionRectWorldX2 = state.selectionRectWorldX1;
                    state.selectionRectWorldY2 = state.selectionRectWorldY1;
                }
            }
        }

        if (isMouseOnScreen && leftMouseDown) {
            if (state.isSelecting) {
                Camera::ScreenToWorld(mouseX, mouseY, &state.selectionRectWorldX2, &state.selectionRectWorldY2);
            }
            else if (!ctrlPressed && !state.isMovingSelection && !state.HasSelection()) {
                if (gridMouseX != state.lastPlaceGridX || gridMouseY != state.lastPlaceGridY) {
                    if (state.selectedSpriteIndex != -1) {
                        const auto& spriteFile = state.selectableSpriteFiles[state.selectedSpriteIndex];
                        BlockData newBlock = { gridMouseX, gridMouseY, spriteFile, state.currentLayer };

                        std::vector<BlockData> blocksToRemove;

                        if (auto overwrittenBlock = Map::GetBlockAt(gridMouseX, gridMouseY, state.currentLayer)) {
                            blocksToRemove.push_back(*overwrittenBlock);
                        }

                        if (spriteFile.find("P.png") != std::string::npos) {
                            if (auto oldPlayerBlock = Map::GetPlayerBlock()) {
                                bool alreadyListed = false;
                                for (const auto& b : blocksToRemove) {
                                    if (b == *oldPlayerBlock) {
                                        alreadyListed = true;
                                        break;
                                    }
                                }
                                if (!alreadyListed) {
                                    blocksToRemove.push_back(*oldPlayerBlock);
                                }
                            }
                        }

                        auto blocksToAdd = std::vector<BlockData>{ newBlock };
                        HistoryManager::DoCommand(std::make_unique<ActionCommand>(blocksToAdd, blocksToRemove));

                        state.lastPlaceGridX = gridMouseX;
                        state.lastPlaceGridY = gridMouseY;
                    }
                }
            }
        }
    }

    if (leftMouseReleased) {
        state.lastPlaceGridX = -1;
        state.lastPlaceGridY = -1;

        if (state.isSelecting) {
            state.isSelecting = false;
        }
        else if (state.isMovingSelection) {
            state.isMovingSelection = false;
            int gridDeltaX = gridMouseX - state.moveDragStartGridX;
            int gridDeltaY = gridMouseY - state.moveDragStartGridY;

            if (gridDeltaX != 0 || gridDeltaY != 0) {
                std::vector<BlockData> blocksToAdd;
                std::vector<BlockData> blocksToRemove = state.movingBlocksOriginalPositions;
                for (const auto& b : state.movingBlocksOriginalPositions) {
                    blocksToAdd.push_back({ b.gridX + gridDeltaX, b.gridY + gridDeltaY, b.spriteFilename, b.layer });
                }
                for (const auto& newBlock : blocksToAdd) {
                    if (auto overwrittenBlock = Map::GetBlockAt(newBlock.gridX, newBlock.gridY, newBlock.layer)) {
                        bool isPartOfMove = std::any_of(blocksToRemove.begin(), blocksToRemove.end(),
                            [&](const auto& b) { return b.gridX == overwrittenBlock->gridX && b.gridY == overwrittenBlock->gridY && b.layer == overwrittenBlock->layer; });
                        if (!isPartOfMove) {
                            blocksToRemove.push_back(*overwrittenBlock);
                        }
                    }
                }
                HistoryManager::DoCommand(std::make_unique<ActionCommand>(blocksToAdd, blocksToRemove));
            }

            state.movingBlocksOriginalPositions.clear();
            state.selectionRectWorldX1 += static_cast<double>(gridDeltaX * gridSize);
            state.selectionRectWorldY1 += static_cast<double>(gridDeltaY * gridSize);
            state.selectionRectWorldX2 += static_cast<double>(gridDeltaX * gridSize);
            state.selectionRectWorldY2 += static_cast<double>(gridDeltaY * gridSize);
        }
    }

    if (rightMouseReleased) {
        state.lastDeleteGridX = -1;
        state.lastDeleteGridY = -1;
    }
}