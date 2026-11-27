#pragma once
#include <string>
#include <vector>
#include "DxLib.h"
#include "render/TextureAtlas.h"

/**
 * @brief 画像リソースを一元管理する静的クラス。
 * @note アトラス化対応に伴い、個別の画像ハンドル管理からTextureAtlasのラッパーへと変更されました。
 */
class ImageManager {
private:
    // 画像アトラスの実体
    static TextureAtlas m_atlas;

public:
    /**
     * @brief 画像読み込み予約を行います。
     * 実際の読み込みとテクスチャ生成は BuildAtlas() で行われます。
     * @param filename 画像ファイルパス
     */
    static void Load(const std::string& filename);

    /**
     * @brief 登録された画像をもとにアトラスを生成します。
     * ゲーム起動時の初期化フェーズで、全てのLoad()呼び出し後に実行してください。
     */
    static void BuildAtlas();

    /**
     * @brief 画像を描画します。
     * @param x X座標
     * @param y Y座標
     * @param filename ファイル名
     * @param transparent 透過有効フラグ（アトラス描画では常に有効として扱われます）
     * @param turnFlag 左右反転フラグ
     */
    static void Draw(float x, float y, const std::string& filename, bool transparent, bool turnFlag);

    /**
     * @brief 画像を拡大縮小描画します。
     */
    static void DrawExtend(float x1, float y1, float x2, float y2, const std::string& filename, bool transparent, bool turnFlag);

    /**
     * @brief 指定画像の矩形情報を取得します。
     * 描画以外の目的でサイズを知りたい場合などに使用します。
     */
    static const AtlasRect* GetImageRect(const std::string& filename);

    /**
     * @brief リソースを解放します。
     */
    static void ReleaseAll();
};