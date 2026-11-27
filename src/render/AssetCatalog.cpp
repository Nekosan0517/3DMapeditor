#include "render/AssetCatalog.h"

/**
 * @brief マップ制作用の画像ファイル名のリストを返します
 * @return std::vector<std::string>
 */
std::vector<std::string> AssetCatalog::GetMapImageFiles() {
    return {
        "assets/Images/0.png",
        "assets/Images/1.png",
        "assets/Images/2.png",
        "assets/Images/3.png",
        "assets/Images/4.png",
        "assets/Images/5.png",
        "assets/Images/6.png",
        "assets/Images/7.png",
        "assets/Images/8.png",
        "assets/Images/9.png",
        "assets/Images/10.png",
        "assets/Images/11.png",
        "assets/Images/12.png",
        "assets/Images/13.png",
        "assets/Images/14.png",
        "assets/Images/15.png",
        "assets/Images/16.png"
    };
}

/**
 * @brief 敵キャラクター用の画像ファイル名のリストを返します
 * @return std::vector<std::string>
 */
std::vector<std::string> AssetCatalog::GetEnemyImageFiles() {
    return {
        "assets/Images/Enemy/0.png",
        "assets/Images/Enemy/1.png",
        "assets/Images/Enemy/2.png",
        "assets/Images/Enemy/3.png",
        "assets/Images/Enemy/4.png"  // [追加] 新しい敵
    };
}

// [追加] プレイヤーとして使用する画像ファイルのリストを返します。
std::vector<std::string> AssetCatalog::GetPlayerImageFiles() {
    return {
        "assets/Images/P.png"
    };
}

// [追加] フラッグ画像のパスを返す
std::string AssetCatalog::GetFlagImageFile() {
    return "assets/Images/Flag.png";
}