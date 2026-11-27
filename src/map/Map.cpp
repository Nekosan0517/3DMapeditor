#include "map/Map.h"
#include <algorithm>
#include <cmath>

// --- 静的メンバー変数の実体定義 ---
Map::BlockMap Map::m_blocks;
std::vector<BlockData> Map::m_flags; // [追加]
std::optional<BlockData> Map::m_playerBlock = std::nullopt;
std::optional<BlockData> Map::m_bossBlock = std::nullopt;
std::set<std::tuple<int, int, int>> Map::m_dirtyChunks;

int Map::m_minimapMinGridX = 0;
int Map::m_minimapMinGridY = 0;
int Map::m_minimapMaxGridX = 0;
int Map::m_minimapMaxGridY = 0;

void Map::Init() {
    m_blocks.clear();
    m_flags.clear(); // [追加]
    m_playerBlock.reset();
    m_bossBlock.reset();
    MarkAllDirty();
}

void Map::MarkChunkDirty(int gridX, int gridY, int layer) {
    int chunkSize = 16;
    int cx = static_cast<int>(floor(static_cast<double>(gridX) / chunkSize));
    int cy = static_cast<int>(floor(static_cast<double>(gridY) / chunkSize));
    m_dirtyChunks.insert({ layer, cx, cy });
}

void Map::AddBlock(int gridX, int gridY, const std::string& spriteFilename, int layer) {
    // ... (プレイヤー、ボスの処理は既存のまま) ...
    if (spriteFilename.find("P.png") != std::string::npos) {
        // ... (既存コード) ...
        if (m_playerBlock.has_value()) {
            auto& oldLayer = m_blocks[m_playerBlock->layer];
            auto& oldRow = oldLayer[m_playerBlock->gridY];
            oldRow.erase(m_playerBlock->gridX);
            MarkChunkDirty(m_playerBlock->gridX, m_playerBlock->gridY, m_playerBlock->layer);
            if (oldRow.empty()) oldLayer.erase(m_playerBlock->gridY);
            if (oldLayer.empty()) m_blocks.erase(m_playerBlock->layer);
        }
        m_playerBlock = BlockData{ gridX, gridY, spriteFilename, layer };
    }
    else if (spriteFilename == "assets/Images/Enemy/4.png") {
        // ... (既存コード) ...
        if (m_bossBlock.has_value()) {
            auto& oldLayer = m_blocks[m_bossBlock->layer];
            auto& oldRow = oldLayer[m_bossBlock->gridY];
            oldRow.erase(m_bossBlock->gridX);
            MarkChunkDirty(m_bossBlock->gridX, m_bossBlock->gridY, m_bossBlock->layer);
            if (oldRow.empty()) oldLayer.erase(m_bossBlock->gridY);
            if (oldLayer.empty()) m_blocks.erase(m_bossBlock->layer);
        }
        m_bossBlock = BlockData{ gridX, gridY, spriteFilename, layer };
    }

    // メインのマップに追加
    m_blocks[layer][gridY][gridX] = { gridX, gridY, spriteFilename, layer };

    // [追加] フラグなら専用リストにも追加
    if (spriteFilename.rfind("FLAG:", 0) == 0) {
        // 重複チェック（念のため）
        auto it = std::find_if(m_flags.begin(), m_flags.end(), [&](const BlockData& b) {
            return b.gridX == gridX && b.gridY == gridY && b.layer == layer;
            });
        if (it != m_flags.end()) {
            *it = { gridX, gridY, spriteFilename, layer };
        }
        else {
            m_flags.push_back({ gridX, gridY, spriteFilename, layer });
        }
    }

    MarkChunkDirty(gridX, gridY, layer);
}

void Map::RemoveBlock(int gridX, int gridY, int layer) {
    // ... (プレイヤー、ボスの削除処理は既存のまま) ...
    if (m_playerBlock.has_value() && m_playerBlock->layer == layer && m_playerBlock->gridX == gridX && m_playerBlock->gridY == gridY) m_playerBlock.reset();
    if (m_bossBlock.has_value() && m_bossBlock->layer == layer && m_bossBlock->gridX == gridX && m_bossBlock->gridY == gridY) m_bossBlock.reset();

    auto layer_it = m_blocks.find(layer);
    if (layer_it == m_blocks.end()) return;
    auto y_it = layer_it->second.find(gridY);
    if (y_it == layer_it->second.end()) return;

    if (y_it->second.count(gridX)) {
        // [追加] 削除対象がフラグならリストからも削除
        const auto& block = y_it->second[gridX];
        if (block.spriteFilename.rfind("FLAG:", 0) == 0) {
            m_flags.erase(
                std::remove_if(m_flags.begin(), m_flags.end(), [&](const BlockData& b) {
                    return b.gridX == gridX && b.gridY == gridY && b.layer == layer;
                    }),
                m_flags.end()
            );
        }

        y_it->second.erase(gridX);
        MarkChunkDirty(gridX, gridY, layer);
    }

    if (y_it->second.empty()) layer_it->second.erase(y_it);
    if (layer_it->second.empty()) m_blocks.erase(layer_it);
}

// [追加] Getterの実装
const std::vector<BlockData>& Map::GetFlags() {
    return m_flags;
}

// ... (その他の関数は既存のまま維持) ...
std::set<std::tuple<int, int, int>> Map::RetrieveDirtyChunks() {
    auto copy = m_dirtyChunks;
    m_dirtyChunks.clear();
    return copy;
}
void Map::MarkAllDirty() {}
bool Map::IsDirty() { return !m_dirtyChunks.empty(); }
void Map::ClearDirtyFlag() {}
std::optional<BlockData> Map::GetPlayerBlock() { return m_playerBlock; }
std::optional<BlockData> Map::GetBossBlock() { return m_bossBlock; }
std::vector<BlockData> Map::GetBlocks() {
    std::vector<BlockData> allBlocks;
    for (const auto& layer_pair : m_blocks) {
        for (const auto& y_pair : layer_pair.second) {
            for (const auto& x_pair : y_pair.second) {
                allBlocks.push_back(x_pair.second);
            }
        }
    }
    return allBlocks;
}
const Map::BlockMap& Map::GetBlocksMap() { return m_blocks; }
std::optional<BlockData> Map::GetBlockAt(int gridX, int gridY, int layer) {
    auto layer_it = m_blocks.find(layer);
    if (layer_it != m_blocks.end()) {
        auto y_it = layer_it->second.find(gridY);
        if (y_it != layer_it->second.end()) {
            auto x_it = y_it->second.find(gridX);
            if (x_it != y_it->second.end()) return x_it->second;
        }
    }
    return std::nullopt;
}
void Map::SetMinimapInfo(int minGridX, int minGridY, int maxGridX, int maxGridY) {
    m_minimapMinGridX = minGridX; m_minimapMinGridY = minGridY;
    m_minimapMaxGridX = maxGridX; m_minimapMaxGridY = maxGridY;
}
void Map::GetMinimapInfo(int* minGridX, int* minGridY, int* maxGridX, int* maxGridY) {
    if (minGridX) *minGridX = m_minimapMinGridX; if (minGridY) *minGridY = m_minimapMinGridY;
    if (maxGridX) *maxGridX = m_minimapMaxGridX; if (maxGridY) *maxGridY = m_minimapMaxGridY;
}