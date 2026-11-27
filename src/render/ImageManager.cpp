#include "render/ImageManager.h"

// --- 静的メンバー変数の実体定義 ---
TextureAtlas ImageManager::m_atlas;

void ImageManager::Load(const std::string& filename) {
    // 即座にロードせず、アトラスへの登録リストに追加する
    m_atlas.RegisterFile(filename);
}

void ImageManager::BuildAtlas() {
    // 全てのLoad呼び出しが終わった後にこれを呼ぶことで、
    // 登録された画像を一括でパッキング・テクスチャ生成する
    // サイズ4096は一般的なGPUなら問題ないサイズ
    m_atlas.Build(4096, 1);
}

void ImageManager::Draw(float x, float y, const std::string& filename, bool transparent, bool turnFlag) {
    // float座標をintにキャストしてアトラスへ渡す
    // transparentフラグはアトラス生成時に透過スクリーンを使用しているため、
    // ここでは特に制御せずとも透過描画される（TextureAtlas内部でTRUE指定済み）
    m_atlas.Draw(filename, static_cast<int>(x), static_cast<int>(y), turnFlag);
}

void ImageManager::DrawExtend(float x1, float y1, float x2, float y2, const std::string& filename, bool transparent, bool turnFlag) {
    m_atlas.DrawExtend(
        filename,
        static_cast<int>(x1), static_cast<int>(y1),
        static_cast<int>(x2), static_cast<int>(y2),
        turnFlag
    );
}

const AtlasRect* ImageManager::GetImageRect(const std::string& filename) {
    return m_atlas.GetRect(filename);
}

void ImageManager::ReleaseAll() {
    m_atlas.Cleanup();
}