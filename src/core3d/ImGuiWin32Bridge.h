#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace Core3D {

// Scaling parameters between DxLib's logical draw screen and the Win32 client area.
struct DrawScreenScale {
    int clientWidth = 0;
    int clientHeight = 0;
    int drawWidth = 0;
    int drawHeight = 0;

    bool IsValid() const {
        return clientWidth > 0 && clientHeight > 0 && drawWidth > 0 && drawHeight > 0;
    }

    bool NeedsScaling() const {
        return IsValid() && (clientWidth != drawWidth || clientHeight != drawHeight);
    }

    double ClientToDrawScaleX() const {
        return static_cast<double>(drawWidth) / static_cast<double>(clientWidth);
    }

    double ClientToDrawScaleY() const {
        return static_cast<double>(drawHeight) / static_cast<double>(clientHeight);
    }

    double DrawToClientScaleX() const {
        return static_cast<double>(clientWidth) / static_cast<double>(drawWidth);
    }

    double DrawToClientScaleY() const {
        return static_cast<double>(clientHeight) / static_cast<double>(drawHeight);
    }
};

// Bridges DxLib's Win32 window procedure, coordinate scaling, and Dear ImGui input.
namespace ImGuiWin32Bridge {

bool Attach(HWND hwnd);
void Detach();

DrawScreenScale QueryDrawScreenScale(HWND hwnd);
LRESULT CallDefaultWinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

} // namespace ImGuiWin32Bridge

} // namespace Core3D

