#include "editor/Edit.h"
#include "app/InputManager.h"
#include "editor/BlockActionHandler.h"
#include "map/Map.h"
#include "app/Camera.h"
#include "editor/HistoryManager.h"
#include "editor/Command.h"
#include "render/AssetCatalog.h" 
#include "DxLib.h"
#include <algorithm>
#include <vector>
#include <cmath>

// --- 静的メンバー変数の実体定義 ---
EditorState Edit::m_state;

void Edit::Init() {
    m_state.Init();
    HistoryManager::Init();
}

void Edit::Update(int gridSize, int screenWidth, int screenHeight) {
    HandleGeneralInput(gridSize);
    BlockActionHandler::HandleMouseInput(gridSize, screenWidth, screenHeight, m_state);

    if (m_state.HasSelection()) {
        HandleBulkSpriteChange(gridSize);
    }
}

void Edit::HandleGeneralInput(int gridSize) {
    if (InputManager::IsKeyPressed(KEY_INPUT_G)) m_state.isGridVisible = !m_state.isGridVisible;
    if (InputManager::IsKeyPressed(KEY_INPUT_UP)) {
        if (!InputManager::IsKeyDown(KEY_INPUT_LCONTROL) && !InputManager::IsKeyDown(KEY_INPUT_RCONTROL))
            m_state.currentLayer = (std::min)(m_state.currentLayer + 1, MAX_LAYERS - 1);
    }
    if (InputManager::IsKeyPressed(KEY_INPUT_DOWN)) {
        if (!InputManager::IsKeyDown(KEY_INPUT_LCONTROL) && !InputManager::IsKeyDown(KEY_INPUT_RCONTROL))
            m_state.currentLayer = (std::max)(m_state.currentLayer - 1, 0);
    }

    if (InputManager::IsKeyPressed(KEY_INPUT_M)) SwitchTileMode(EditorState::TileMode::Map);
    if (InputManager::IsKeyPressed(KEY_INPUT_E)) SwitchTileMode(EditorState::TileMode::Enemy);
    if (InputManager::IsKeyPressed(KEY_INPUT_P)) SwitchTileMode(EditorState::TileMode::Player);
    if (InputManager::IsKeyPressed(KEY_INPUT_F)) SwitchTileMode(EditorState::TileMode::Flag);

    bool ctrl = InputManager::IsKeyDown(KEY_INPUT_LCONTROL) || InputManager::IsKeyDown(KEY_INPUT_RCONTROL);
    bool alt = InputManager::IsKeyDown(KEY_INPUT_LALT) || InputManager::IsKeyDown(KEY_INPUT_RALT);

    if (ctrl) {
        if (InputManager::IsKeyPressed(KEY_INPUT_C)) HandleCopy(gridSize);
        if (InputManager::IsKeyPressed(KEY_INPUT_X)) HandleCut(gridSize);
        if (InputManager::IsKeyPressed(KEY_INPUT_V)) HandlePaste(gridSize);
        if (InputManager::IsKeyPressed(KEY_INPUT_Z)) HistoryManager::Undo();
        if (InputManager::IsKeyPressed(KEY_INPUT_Y)) HistoryManager::Redo();
        if (InputManager::IsKeyPressed(KEY_INPUT_UP)) m_state.minimapZoom *= 1.2f;
        if (InputManager::IsKeyPressed(KEY_INPUT_DOWN)) m_state.minimapZoom /= 1.2f;
        m_state.minimapZoom = (std::clamp)(m_state.minimapZoom, 0.2f, 5.0f);
    }
    else if (!alt && m_state.currentTileMode != EditorState::TileMode::Flag) {
        int wheel = InputManager::GetMouseWheelScroll();
        if (wheel != 0 && !m_state.selectableSpriteFiles.empty() && !m_state.HasSelection()) {
            m_state.selectedSpriteIndex += (wheel > 0) ? -1 : 1;
            int size = static_cast<int>(m_state.selectableSpriteFiles.size());
            if (m_state.selectedSpriteIndex < 0) m_state.selectedSpriteIndex = size - 1;
            if (m_state.selectedSpriteIndex >= size) m_state.selectedSpriteIndex = 0;
        }
    }
}

/**
 * @brief 現在マップ上にある全フラッグをスキャンし、次に配置すべき番号を算出します。
 */
void Edit::UpdateNextFlagNumber() {
    const auto& blockMap = Map::GetBlocksMap();
    bool numberUsed[4096] = { false }; // 十分な大きさの配列

    // 全レイヤーから全フラッグをチェック
    for (const auto& layer_pair : blockMap) {
        for (const auto& y_pair : layer_pair.second) {
            for (const auto& x_pair : y_pair.second) {
                const auto& block = x_pair.second;
                if (block.spriteFilename.rfind("FLAG:", 0) == 0) {
                    try {
                        int num = std::stoi(block.spriteFilename.substr(5));
                        if (num >= 0 && num < 4096) {
                            numberUsed[num] = true;
                        }
                    }
                    catch (...) {}
                }
            }
        }
    }

    // 0から順に最も若くて、見つからない未使用の番号をその番号とする
    int nextNum = 0;
    while (nextNum < 4096 && numberUsed[nextNum]) {
        nextNum++;
    }
    m_state.nextFlagNumber = nextNum;
}

/**
 * @brief フラッグが削除されたなどに、全体の番号を0から振り直します。
 */
void Edit::ReorganizeFlags() {
    const auto& blockMap = Map::GetBlocksMap();
    std::vector<BlockData> oldFlags;
    
    // 全レイヤーから全フラッグを収集
    for (const auto& layer_pair : blockMap) {
        for (const auto& y_pair : layer_pair.second) {
            for (const auto& x_pair : y_pair.second) {
                const auto& block = x_pair.second;
                if (block.spriteFilename.rfind("FLAG:", 0) == 0) {
                    oldFlags.push_back(block);
                }
            }
        }
    }

    if (oldFlags.empty()) {
        UpdateNextFlagNumber();
        return;
    }

    std::sort(oldFlags.begin(), oldFlags.end(), [](const BlockData& a, const BlockData& b) {
        try {
            return std::stoi(a.spriteFilename.substr(5)) < std::stoi(b.spriteFilename.substr(5));
        }
        catch (...) { return false; }
        });

    std::vector<BlockData> newFlags;
    int newNumber = 0;
    for (const auto& oldFlag : oldFlags) {
        newFlags.push_back({ oldFlag.gridX, oldFlag.gridY, "FLAG:" + std::to_string(newNumber), oldFlag.layer });
        newNumber++;
    }

    // 変更が必要な場合のみコマンドを発行
    if (newFlags != oldFlags) {
        HistoryManager::DoCommand(std::make_unique<ActionCommand>(newFlags, oldFlags));
    }
    UpdateNextFlagNumber();
}

void Edit::SwitchTileMode(EditorState::TileMode newMode) {
    if (m_state.currentTileMode == newMode) return;
    m_state.currentTileMode = newMode;
    m_state.selectableSpriteFiles.clear();
    m_state.selectedSpriteIndex = -1;
    m_state.ClearSelection();

    switch (newMode) {
    case EditorState::TileMode::Map:
        m_state.selectableSpriteFiles = AssetCatalog::GetMapImageFiles();
        break;
    case EditorState::TileMode::Enemy:
        m_state.selectableSpriteFiles = AssetCatalog::GetEnemyImageFiles();
        break;
    case EditorState::TileMode::Player:
        m_state.selectableSpriteFiles = AssetCatalog::GetPlayerImageFiles();
        break;
    case EditorState::TileMode::Flag:
        UpdateNextFlagNumber(); // フラッグモードに切り替えた時に次の番号を計算
        break;
    }
    if (!m_state.selectableSpriteFiles.empty()) {
        m_state.selectedSpriteIndex = 0;
    }
}

void Edit::HandleCopy(int gridSize) {
    m_state.clipboard.clear();
    auto selectedBlocks = BlockActionHandler::GetSelectedBlocks(gridSize, m_state);
    if (selectedBlocks.empty()) return;

    int minX = selectedBlocks.front().gridX;
    int minY = selectedBlocks.front().gridY;
    for (const auto& block : selectedBlocks) {
        minX = (std::min)(minX, block.gridX);
        minY = (std::min)(minY, block.gridY);
    }

    for (const auto& block : selectedBlocks) {
        BlockData relativeBlock = block;
        relativeBlock.gridX -= minX;
        relativeBlock.gridY -= minY;
        m_state.clipboard.push_back(relativeBlock);
    }
}

void Edit::HandleCut(int gridSize) {
    auto selectedBlocks = BlockActionHandler::GetSelectedBlocks(gridSize, m_state);
    if (selectedBlocks.empty()) return;

    HandleCopy(gridSize);

    auto added = std::vector<BlockData>{};
    HistoryManager::DoCommand(std::make_unique<ActionCommand>(added, selectedBlocks));
    m_state.ClearSelection();
}

void Edit::HandlePaste(int gridSize) {
    if (m_state.clipboard.empty()) return;

    m_state.ClearSelection();

    int mouseX, mouseY;
    InputManager::GetCursorPosition(&mouseX, &mouseY);
    double worldMouseX, worldMouseY;
    Camera::ScreenToWorld(mouseX, mouseY, &worldMouseX, &worldMouseY);
    int gridMouseX = static_cast<int>(floor(worldMouseX / gridSize));
    int gridMouseY = static_cast<int>(floor(worldMouseY / gridSize));

    std::vector<BlockData> blocksToAdd;
    std::vector<BlockData> blocksToRemove;

    for (const auto& relativeBlock : m_state.clipboard) {
        BlockData newBlock = relativeBlock;
        newBlock.gridX += gridMouseX;
        newBlock.gridY += gridMouseY;
        blocksToAdd.push_back(newBlock);
    }

    for (const auto& newBlock : blocksToAdd) {
        if (auto overwrittenBlock = Map::GetBlockAt(newBlock.gridX, newBlock.gridY, newBlock.layer)) {
            blocksToRemove.push_back(*overwrittenBlock);
        }
    }

    if (!blocksToAdd.empty()) {
        HistoryManager::DoCommand(std::make_unique<ActionCommand>(blocksToAdd, blocksToRemove));
    }
}

void Edit::HandleBulkSpriteChange(int gridSize) {
    int wheelScroll = InputManager::GetMouseWheelScroll();
    if (wheelScroll == 0 || m_state.selectableSpriteFiles.empty()) return;

    m_state.selectedSpriteIndex += (wheelScroll > 0) ? -1 : 1;
    int size = static_cast<int>(m_state.selectableSpriteFiles.size());
    if (m_state.selectedSpriteIndex < 0) m_state.selectedSpriteIndex = size - 1;
    if (m_state.selectedSpriteIndex >= size) m_state.selectedSpriteIndex = 0;

    m_state.stagedBlocksForPreview.clear();
    const std::string& newSpriteFile = m_state.selectableSpriteFiles.at(m_state.selectedSpriteIndex);

    double worldX1 = (std::min)(m_state.selectionRectWorldX1, m_state.selectionRectWorldX2);
    double worldY1 = (std::min)(m_state.selectionRectWorldY1, m_state.selectionRectWorldY2);
    double worldX2 = (std::max)(m_state.selectionRectWorldX1, m_state.selectionRectWorldX2);
    double worldY2 = (std::max)(m_state.selectionRectWorldY1, m_state.selectionRectWorldY2);
    int gridXStart = static_cast<int>(floor(worldX1 / gridSize));
    int gridYStart = static_cast<int>(floor(worldY1 / gridSize));
    int gridXEnd = static_cast<int>(floor(worldX2 / gridSize));
    int gridYEnd = static_cast<int>(floor(worldY2 / gridSize));

    for (int y = gridYStart; y <= gridYEnd; ++y) {
        for (int x = gridXStart; x <= gridXEnd; ++x) {
            m_state.stagedBlocksForPreview.push_back({ x, y, newSpriteFile, m_state.currentLayer });
        }
    }
}

int Edit::GetCurrentLayer() { return m_state.currentLayer; }
bool Edit::IsGridVisible() { return m_state.isGridVisible; }
const EditorState& Edit::GetState() { return m_state; }