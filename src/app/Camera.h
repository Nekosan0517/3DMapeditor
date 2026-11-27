#pragma once

/**
 * @brief 2D空間のカメラを管理する静的クラス。
 * * ワールド座標のどの範囲を画面に表示するかを決定します。
 * パン（視点移動）とズームの機能を提供します。
 */
class Camera {
private:
    // カメラのワールド座標 (表示領域の左上)
    static double m_x, m_y;
    // カメラのズーム倍率
    static double m_zoom;

    // 中ドラッグによるパン操作中かどうかのフラグ
    static bool m_isDragging;
    // パン操作開始時のマウス座標
    static int m_dragStartX, m_dragStartY;
    // パン操作開始時のカメラ座標
    static double m_cameraStartX, m_cameraStartY;

    // ズーム関連の定数
    static const double DEFAULT_ZOOM;         // デフォルトのズーム倍率
    static const double MIN_ZOOM;             // 最小ズーム倍率
    static const double MAX_ZOOM;             // 最大ズーム倍率
    static const double ZOOM_STEP_MULTIPLIER; // ズーム操作1回あたりの変化率

    // カメラがワールドの範囲外に出ないように座標を制限する
    static void ClampPosition();

public:
    // カメラを初期化する
    static void Init();
    // 毎フレームのカメラ操作（パン、ズーム）を処理する
    static void Update();

    // 現在のカメラのX座標を取得する
    static double GetX();
    // 現在のカメラのY座標を取得する
    static double GetY();
    // 現在のズーム倍率を取得する
    static double GetZoom();

    // ワールド座標をスクリーン座標に変換する
    static void WorldToScreen(double worldX, double worldY, int* outScreenX, int* outScreenY);
    // スクリーン座標をワールド座標に変換する
    static void ScreenToWorld(int screenX, int screenY, double* outWorldX, double* outWorldY);
};