#pragma once
#include <string>

/**
 * @brief ゲーム全体で共有される不変の設定値を管理する静的クラス。
 * * ウィンドウサイズやワールドの広さなど、ハードコーディングされがちな値を
 * 一元管理することで、変更を容易にします。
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

    /**
     * @brief ワールドの最大幅を取得します。
     * @return unsigned int ワールドの最大幅（符号なし整数の最大値）。実質的に無限として扱われます。
     */
    static unsigned int GetWorldWidth() { return (unsigned int)-1; }

    /**
     * @brief ワールドの最大高さを取得します。
     * @return unsigned int ワールドの最大高さ（符号なし整数の最大値）。実質的に無限として扱われます。
     */
    static unsigned int GetWorldHeight() { return (unsigned int)-1; }

    /**
     * @brief グリッド1マスのピクセルサイズを取得します。
     * @return int グリッドのサイズ。
     */
    static int GetGridSize() { return 32; }

    /**
     * @brief デフォルトのマップファイル名を取得します。
     * @return std::string ファイル名。
     */
    static std::string GetDefaultMapFileName() { return "mapdata.csv"; }


private:
    // このクラスは静的メンバーのみで構成されるため、インスタンス化を禁止します。
    Config() = delete;
    ~Config() = delete;
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;
};