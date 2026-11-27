#include "render/TextureAtlas.h"
#include <algorithm>
#include <iostream>
#include <windows.h> // MultiByteToWideChar用

// --- 文字列変換ヘルパー ---
// プロジェクトがUnicode設定(TCHAR=wchar_t)の場合とマルチバイト設定(TCHAR=char)の場合で切り替える
#ifdef UNICODE
std::wstring ToTString(const std::string& str) {
    if (str.empty()) return std::wstring();
    // UTF-8 (std::string) -> WideChar (std::wstring)
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
    std::wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
    return wstrTo;
}
#else
std::string ToTString(const std::string& str) {
    return str; // マルチバイト設定ならそのまま
}
#endif

// コンストラクタ
TextureAtlas::TextureAtlas()
    : m_atlasHandle(-1)
    , m_atlasWidth(0)
    , m_atlasHeight(0)
{
}

// デストラクタ
TextureAtlas::~TextureAtlas() {
    Cleanup();
}

void TextureAtlas::RegisterFile(const std::string& filename) {
    m_filesToPack.push_back(filename);
}

void TextureAtlas::Cleanup() {
    if (m_atlasHandle != -1) {
        DeleteGraph(m_atlasHandle);
        m_atlasHandle = -1;
    }
    m_rectMap.clear();
    m_filesToPack.clear();
    m_atlasWidth = 0;
    m_atlasHeight = 0;
}

bool TextureAtlas::Build(int maxTextureSize, int padding) {
    if (m_filesToPack.empty()) return false;

    // 1. 全画像を一時的にメモリに読み込み、サイズ情報を取得する
    std::vector<ImageInfo> images;
    images.reserve(m_filesToPack.size());

    int prevDrawScreen = GetDrawScreen();

    for (const auto& file : m_filesToPack) {
        // [修正] TCHAR型へ変換してロード
        auto tFilename = ToTString(file);
        int handle = LoadGraph(tFilename.c_str());

        if (handle == -1) {
            continue;
        }

        int w, h;
        GetGraphSize(handle, &w, &h);
        images.push_back({ file, w, h, handle });
    }

    if (images.empty()) return false;

    // 2. パッキングのために高さ順（降順）にソート
    std::sort(images.begin(), images.end(), [](const ImageInfo& a, const ImageInfo& b) {
        return a.originalHeight > b.originalHeight;
        });

    // 3. 配置座標を計算
    auto requiredSize = PerformPacking(images, maxTextureSize, padding);
    m_atlasWidth = requiredSize.first;
    m_atlasHeight = requiredSize.second;

    // 4. アトラス用テクスチャ作成
    m_atlasHandle = MakeScreen(m_atlasWidth, m_atlasHeight, TRUE);
    if (m_atlasHandle == -1) {
        for (const auto& img : images) DeleteGraph(img.handle);
        return false;
    }

    // 5. アトラスへの焼きこみ
    SetDrawScreen(m_atlasHandle);
    ClearDrawScreen();
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    for (const auto& img : images) {
        const auto& rect = m_rectMap[img.filename];
        if (rect.isValid) {
            DrawGraph(rect.x, rect.y, img.handle, TRUE);
        }
        DeleteGraph(img.handle);
    }

    SetDrawScreen(prevDrawScreen);
    m_filesToPack.clear();

    return true;
}

std::pair<int, int> TextureAtlas::PerformPacking(std::vector<ImageInfo>& images, int maxSize, int padding) {
    int currentX = padding;
    int currentY = padding;
    int currentRowHeight = 0;
    int neededWidth = 0;
    int neededHeight = 0;

    for (const auto& img : images) {
        if (currentX + img.originalWidth + padding > maxSize) {
            currentX = padding;
            currentY += currentRowHeight + padding;
            currentRowHeight = 0;

            if (currentY + img.originalHeight + padding > maxSize) {
                m_rectMap[img.filename] = { 0, 0, 0, 0, false };
                continue;
            }
        }

        AtlasRect rect;
        rect.x = currentX;
        rect.y = currentY;
        rect.width = img.originalWidth;
        rect.height = img.originalHeight;
        rect.isValid = true;
        m_rectMap[img.filename] = rect;

        currentX += img.originalWidth + padding;

        if (img.originalHeight > currentRowHeight) {
            currentRowHeight = img.originalHeight;
        }

        if (currentX > neededWidth) neededWidth = currentX;
        if (currentY + currentRowHeight + padding > neededHeight) neededHeight = currentY + currentRowHeight + padding;
    }

    return { neededWidth, neededHeight };
}

void TextureAtlas::Draw(const std::string& filename, int x, int y, bool turnFlag) {
    const AtlasRect* rect = GetRect(filename);
    if (!rect || !rect->isValid || m_atlasHandle == -1) return;

    DrawRectGraph(
        x, y,
        rect->x, rect->y,
        rect->width, rect->height,
        m_atlasHandle,
        TRUE,
        turnFlag
    );
}

void TextureAtlas::DrawExtend(const std::string& filename, int x1, int y1, int x2, int y2, bool turnFlag) {
    const AtlasRect* rect = GetRect(filename);
    if (!rect || !rect->isValid || m_atlasHandle == -1) return;

    // 描画先の中心座標と拡大率を計算する
    int drawWidth = std::abs(x2 - x1);
    int drawHeight = std::abs(y2 - y1);
    int centerX = (x1 + x2) / 2;
    int centerY = (y1 + y2) / 2;

    double scaleX = (double)drawWidth / rect->width;
    double scaleY = (double)drawHeight / rect->height;

    // DrawRectExtendGraphの反転描画（座標入れ替え）で右側が欠ける不具合の回避策として
    // DrawRectRotaGraphを使用する
    DrawRectRotaGraph(
        centerX, centerY,
        rect->x, rect->y,
        rect->width, rect->height,
        scaleX, scaleY,
        0.0,
        m_atlasHandle,
        TRUE,
        turnFlag
    );
}

const AtlasRect* TextureAtlas::GetRect(const std::string& filename) const {
    auto it = m_rectMap.find(filename);
    if (it != m_rectMap.end()) {
        return &it->second;
    }
    return nullptr;
}