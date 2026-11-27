#pragma once

/**
 * @brief アプリケーション全体で共有される不変の設定値を管理する静的クラス。
 */
class Config {
public:
    /**
     * @brief ウィンドウの幅を取得します。
     * @return int ウィンドウの幅（ピクセル単位）。
     */
    static int GetWindowWidth() { return 1280; }

    /**
     * @brief ウィンドウの高さを取得します。
     * @return int ウィンドウの高さ（ピクセル単位）。
     */
    static int GetWindowHeight() { return 720; }

private:
    Config() = delete;
    ~Config() = delete;
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;
};
