#pragma once
#include <string>

/**
 * @brief CSVファイルからマップデータを読み込む機能を提供する静的クラス。
 */
class MapLoad {
public:
    /**
     * @brief CSVファイルからマップデータを読み込み、Mapクラスに自動配置します。
     * @param csvFilename 読み込むCSVファイル名。
     * @return 成功した場合は true、失敗した場合は false。
     */
    static bool LoadMapFromCSV(const std::string& csvFilename);

private:
    // スプライト番号の文字列から完全なファイルパスを生成します。
    static std::string FormatSpriteFilename(const std::string& spriteNumber);
};