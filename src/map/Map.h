#pragma once
#include <vector>
#include <string>
#include <optional> // これがないとエラーになります
#include <map>
#include <set>      // これがないとエラーになります
#include <tuple>    // これがないとエラーになります

struct BlockData {
    int gridX;
    int gridY;
    std::string spriteFilename;
    int layer;

    bool operator==(const BlockData& other) const {
        return gridX == other.gridX && gridY == other.gridY && layer == other.layer;
    }
};

class Map {
private:
    using BlockLayer = std::map<int, BlockData>;
    using BlockMapPlane = std::map<int, BlockLayer>;
    using BlockMap = std::map<int, BlockMapPlane>;

    static BlockMap m_blocks;
    static std::vector<BlockData> m_flags; // [追加]

    static std::optional<BlockData> m_playerBlock;
    static std::optional<BlockData> m_bossBlock;
    static std::set<std::tuple<int, int, int>> m_dirtyChunks; // [追加]

    static int m_minimapMinGridX, m_minimapMinGridY;
    static int m_minimapMaxGridX, m_minimapMaxGridY;

    static const int CHUNK_SIZE = 16;

    static void MarkChunkDirty(int gridX, int gridY, int layer);

public:
    static void Init();
    static void AddBlock(int gridX, int gridY, const std::string& spriteFilename, int layer);
    static void RemoveBlock(int gridX, int gridY, int layer);
    static std::vector<BlockData> GetBlocks();
    static const BlockMap& GetBlocksMap();

    // [追加] フラグリストの取得
    static const std::vector<BlockData>& GetFlags();

    static std::optional<BlockData> GetBlockAt(int gridX, int gridY, int layer);
    static std::optional<BlockData> GetPlayerBlock();
    static std::optional<BlockData> GetBossBlock();

    static std::set<std::tuple<int, int, int>> RetrieveDirtyChunks();
    static void MarkAllDirty();
    static bool IsDirty();
    static void ClearDirtyFlag();
    static void SetMinimapInfo(int minGridX, int minGridY, int maxGridX, int maxGridY);
    static void GetMinimapInfo(int* minGridX, int* minGridY, int* maxGridX, int* maxGridY);
    static int GetChunkSize() { return CHUNK_SIZE; }
};