#pragma once
#include <string>
#include <vector>
#include <map>
#include "DxLib.h"

/**
 * @brief アトラス内の各画像の配置情報
 */
struct AtlasRect {
    int x;          // アトラス上のX座標
    int y;          // アトラス上のY座標
    int width;      // 幅
    int height;     // 高さ
    bool isValid;   // 正常にパッキングされたかどうかのフラグ
};

/**
 * @brief 複数の画像を1枚の巨大なテクスチャ（アトラス）に統合・管理するクラス。
 * 描画コールのオーバーヘッド削減とリソース管理の効率化を目的とする。
 */
class TextureAtlas {
public:
    TextureAtlas();
    ~TextureAtlas();

    /**
     * @brief アトラスに含める画像ファイルを登録します。
     * 実際の読み込みと生成は Build() で行われます。
     * @param filename 画像のファイルパス
     */
    void RegisterFile(const std::string& filename);

    /**
     * @brief 登録された画像をもとにアトラスを生成します。
     * @param maxTextureSize アトラスの最大幅・高さ（例: 2048, 4096）。GPUの制限に注意。
     * @param padding 画像間の隙間（ピクセル単位）。隣接ピクセルの混入（ブリーディング）防止用。
     * @return 成功したら true
     */
    bool Build(int maxTextureSize = 4096, int padding = 1);

    /**
     * @brief アトラスを使用して画像を描画します（DrawGraph相当）。
     * @param filename 元の画像ファイル名
     * @param x スクリーン上のX座標
     * @param y スクリーン上のY座標
     * @param turnFlag 左右反転フラグ
     */
    void Draw(const std::string& filename, int x, int y, bool turnFlag);

    /**
     * @brief アトラスを使用して画像を拡大縮小描画します（DrawExtendGraph相当）。
     * @param filename 元の画像ファイル名
     * @param x1 描画先の左上X座標
     * @param y1 描画先の左上Y座標
     * @param x2 描画先の右下X座標
     * @param y2 描画先の右下Y座標
     * @param turnFlag 左右反転フラグ
     */
    void DrawExtend(const std::string& filename, int x1, int y1, int x2, int y2, bool turnFlag);

    /**
     * @brief 指定した画像のアトラス情報を取得します。
     */
    const AtlasRect* GetRect(const std::string& filename) const;

    /**
     * @brief リソースを解放します。
     */
    void Cleanup();

private:
    // 生成されたアトラスのテクスチャハンドル
    int m_atlasHandle;

    // アトラスの実際のサイズ
    int m_atlasWidth;
    int m_atlasHeight;

    // パッキング待ちのファイルリスト
    std::vector<std::string> m_filesToPack;

    // ファイル名（キー）からアトラス上の矩形情報へのマッピング
    std::map<std::string, AtlasRect> m_rectMap;

    // --- 内部ヘルパー構造体 ---
    struct ImageInfo {
        std::string filename;
        int originalWidth;
        int originalHeight;
        int handle; // 一時的なロード用ハンドル
    };

    /**
     * @brief 簡易的なパッキングアルゴリズム（Shelf Algorithm / Row-based）を実行します。
     * @param images ロードされた画像情報のリスト
     * @param maxSize アトラスの最大サイズ
     * @param padding パディング
     * @return アトラスの必要サイズ（幅、高さ）
     */
    std::pair<int, int> PerformPacking(std::vector<ImageInfo>& images, int maxSize, int padding);
};