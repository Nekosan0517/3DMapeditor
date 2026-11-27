#pragma once
#include <string>
#include <vector>
#include "map/Map.h"

/**
 * @brief 現在のマップデータをCSVファイルに出力する機能を提供する静的クラス。
 */
class MapOutput {
public:
    /**
     * @brief 現在のマップデータを指定されたCSVファイルに保存します。
     * @param csvFilename 保存先のCSVファイル名。
     * @param blocks Mapクラスから取得したブロックデータのベクター。
     * @return 保存に成功した場合は true、失敗した場合は false。
     */
    static bool SaveMapToCSV(const std::string& csvFilename, const std::vector<BlockData>& blocks);

private:
    // スプライトファイル名から数値部分を抽出します。
    static std::string ExtractSpriteNumber(const std::string& spriteFilename);
};