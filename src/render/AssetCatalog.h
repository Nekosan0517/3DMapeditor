#pragma once
#include <vector>
#include <string>

/**
 * @brief 使用するアセット（画像ファイル）の情報を一元管理する静的クラス。
 */
class AssetCatalog {
public:
    // マップチップとして使用する画像ファイルのリストを取得します。
    static std::vector<std::string> GetMapImageFiles();

    // 敵キャラクターとして使用する画像ファイルのリストを取得します。
    static std::vector<std::string> GetEnemyImageFiles();

    // [追加] フラッグとして使用する画像ファイルのパスを取得します。
    static std::string GetFlagImageFile();
    
    // [追加] プレイヤーとして使用する画像ファイルのリストを取得します。
    static std::vector<std::string> GetPlayerImageFiles();
};
