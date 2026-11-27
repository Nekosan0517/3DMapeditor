#pragma once
#include <string>

// 画面下部に一定時間表示するステータスメッセージ
struct StatusMessage {
    static constexpr int kDefaultFrames = 180;

    std::string text;
    int timer = 0;

    void Show(const std::string& message, int frames = kDefaultFrames) {
        text = message;
        timer = frames;
    }
    void Tick() {
        if (timer > 0) timer--;
    }
};

// DxLib で描画する 2D エディタの操作ヘルプ・状態表示・ステータスメッセージ
namespace HudOverlay {
void Draw(int screenWidth, int screenHeight, const StatusMessage& message);
}
