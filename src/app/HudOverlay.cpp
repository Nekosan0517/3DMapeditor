#include "app/HudOverlay.h"
#include "app/Camera.h"
#include "editor/Edit.h"
#include "DxLib.h"

namespace HudOverlay {

void Draw(int screenWidth, int screenHeight, const StatusMessage& message) {
    const unsigned int whiteColor = GetColor(220, 220, 220);
    const unsigned int titleColor = GetColor(180, 220, 255);
    int uiOffsetY = 10;
    const int uiLineHeight = 18;
    const int uiOffsetX = 10;

    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "Layer: %d / %d (Up/Down)", Edit::GetCurrentLayer() + 1, Edit::MAX_LAYERS);
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "Zoom: %.2fx", Camera::GetZoom());
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "Grid: %s (G)", Edit::IsGridVisible() ? "ON" : "OFF");
    uiOffsetY += uiLineHeight * 3 / 2;

    DrawFormatString(uiOffsetX, uiOffsetY, titleColor, "[Camera]");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Pan: Middle Drag");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Zoom: ALT + Wheel");
    uiOffsetY += uiLineHeight * 3 / 2;

    DrawFormatString(uiOffsetX, uiOffsetY, titleColor, "[Edit]");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Sprite: Wheel");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Place/Delete: L/R-Click");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Select/Move: Ctrl + L-Drag");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Copy/Cut/Paste: Ctrl+C/X/V");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Undo/Redo: Ctrl+Z/Y");
    uiOffsetY += uiLineHeight * 3 / 2;

    DrawFormatString(uiOffsetX, uiOffsetY, titleColor, "[System]");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Save/Load: F5/F9");
    uiOffsetY += uiLineHeight;
    DrawFormatString(uiOffsetX, uiOffsetY, whiteColor, "  Exit: ESC");

    if (message.timer > 0 && !message.text.empty()) {
        unsigned int msgColor = GetColor(255, 255, 0);

        int msgWidth = GetDrawStringWidth(message.text.c_str(), (int)message.text.length());
        int drawX = screenWidth / 2 - msgWidth / 2;
        int drawY = screenHeight - 50;

        DrawBox(drawX - 5, drawY - 5, drawX + msgWidth + 5, drawY + 25, GetColor(0, 0, 0), TRUE);
        DrawFormatString(drawX, drawY, msgColor, "%s", message.text.c_str());
    }
}

} // namespace HudOverlay
