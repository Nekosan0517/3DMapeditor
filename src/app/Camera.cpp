#include "app/Camera.h"
#include "app/InputManager.h"
#include "app/Config.h"
#include "DxLib.h"
#include <algorithm> // std::clamp, std::max のために必要
#include <cmath>     // std::min のために必要

// --- 静的メンバー変数の実体定義 ---
double Camera::m_x = 0.0;
double Camera::m_y = 0.0;
double Camera::m_zoom = 1.0;
bool Camera::m_isDragging = false;
int Camera::m_dragStartX = 0;
int Camera::m_dragStartY = 0;
double Camera::m_cameraStartX = 0.0;
double Camera::m_cameraStartY = 0.0;
const double Camera::DEFAULT_ZOOM = 1.0;
const double Camera::MIN_ZOOM = 0.05;
const double Camera::MAX_ZOOM = 6.0;
const double Camera::ZOOM_STEP_MULTIPLIER = 1.1;

/**
 * @brief カメラの状態を初期値にリセットします。
 */
void Camera::Init() {
    m_x = 0.0;
    m_y = 0.0;
    m_zoom = DEFAULT_ZOOM;
    m_isDragging = false;
}

// --- ゲッター関数 ---
double Camera::GetX() { return m_x; }
double Camera::GetY() { return m_y; }
double Camera::GetZoom() { return m_zoom; }

/**
 * @brief カメラ座標がワールドの境界線をはみ出さないように調整します。
 */
void Camera::ClampPosition() {
    double visibleWorldWidth = static_cast<double>(Config::GetWindowWidth()) / m_zoom;
    double visibleWorldHeight = static_cast<double>(Config::GetWindowHeight()) / m_zoom;

    // [修正] スタイル統一
    double maxX = (std::max)(0.0, static_cast<double>(Config::GetWorldWidth()) - visibleWorldWidth);
    double maxY = (std::max)(0.0, static_cast<double>(Config::GetWorldHeight()) - visibleWorldHeight);

    m_x = (std::clamp)(m_x, 0.0, maxX);
    m_y = (std::clamp)(m_y, 0.0, maxY);
}

/**
 * @brief 毎フレームのカメラの更新処理。入力に応じてパン・ズームを行います。
 */
void Camera::Update() {
    if (InputManager::IsKeyDown(KEY_INPUT_LALT) || InputManager::IsKeyDown(KEY_INPUT_RALT)) {
        int wheelScroll = InputManager::GetMouseWheelScroll();
        if (wheelScroll != 0) {
            double zoomFactor = (wheelScroll > 0) ? ZOOM_STEP_MULTIPLIER : (1.0 / ZOOM_STEP_MULTIPLIER);
            m_zoom *= zoomFactor;
            // [修正] スタイル統一
            m_zoom = (std::clamp)(m_zoom, MIN_ZOOM, MAX_ZOOM);
        }
    }

    if (InputManager::IsMouseButtonPressed(MOUSE_INPUT_MIDDLE)) {
        m_isDragging = true;
        InputManager::GetCursorPosition(&m_dragStartX, &m_dragStartY);
        m_cameraStartX = m_x;
        m_cameraStartY = m_y;
    }
    if (InputManager::IsMouseButtonReleased(MOUSE_INPUT_MIDDLE)) {
        m_isDragging = false;
    }
    if (m_isDragging) {
        int currentMouseX, currentMouseY;
        InputManager::GetCursorPosition(&currentMouseX, &currentMouseY);
        double deltaX = static_cast<double>(currentMouseX - m_dragStartX) / m_zoom;
        double deltaY = static_cast<double>(currentMouseY - m_dragStartY) / m_zoom;
        m_x = m_cameraStartX - deltaX;
        m_y = m_cameraStartY - deltaY;
    }

    ClampPosition();
}

/**
 * @brief ワールド座標系の座標を、画面上のスクリーン座標に変換します。
 */
void Camera::WorldToScreen(double worldX, double worldY, int* outScreenX, int* outScreenY) {
    if (outScreenX) {
        *outScreenX = static_cast<int>((worldX - m_x) * m_zoom + 0.5);
    }
    if (outScreenY) {
        *outScreenY = static_cast<int>((worldY - m_y) * m_zoom + 0.5);
    }
}

/**
 * @brief 画面上のスクリーン座標を、ワールド座標系の座標に変換します。
 */
void Camera::ScreenToWorld(int screenX, int screenY, double* outWorldX, double* outWorldY) {
    if (outWorldX) {
        *outWorldX = (static_cast<double>(screenX) / m_zoom) + m_x;
    }
    if (outWorldY) {
        *outWorldY = (static_cast<double>(screenY) / m_zoom) + m_y;
    }
}