#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ImGuiWin32Bridge.h"

#include "DxLib.h"
#include "core3d/ImGuiImeController.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace Core3D {
namespace ImGuiWin32Bridge {

namespace {

bool s_attached = false;
BYTE s_dbcsLeadByte = 0;

LPARAM RemapClientMouseLParamToDrawScreen(HWND hwnd, LPARAM lParam) {
    const DrawScreenScale scale = QueryDrawScreenScale(hwnd);
    if (!scale.NeedsScaling()) {
        return lParam;
    }

    const int rawX = static_cast<int>(static_cast<short>(LOWORD(lParam)));
    const int rawY = static_cast<int>(static_cast<short>(HIWORD(lParam)));
    const int scaledX = std::clamp(
        static_cast<int>(std::lround(static_cast<double>(rawX) * scale.ClientToDrawScaleX())),
        -32768, 32767);
    const int scaledY = std::clamp(
        static_cast<int>(std::lround(static_cast<double>(rawY) * scale.ClientToDrawScaleY())),
        -32768, 32767);
    return MAKELPARAM(scaledX, scaledY);
}

bool TryHandleAnsiDbcsChar(WPARAM wParam) {
    const BYTE b = static_cast<BYTE>(wParam & 0xFFu);
    if (s_dbcsLeadByte != 0) {
        const char bytes[2] = { static_cast<char>(s_dbcsLeadByte), static_cast<char>(b) };
        s_dbcsLeadByte = 0;
        wchar_t wch = 0;
        if (MultiByteToWideChar(CP_ACP, 0, bytes, 2, &wch, 1) == 1) {
            ImGui::GetIO().AddInputCharacterUTF16(static_cast<ImWchar16>(wch));
        }
        return true;
    }
    if (wParam >= 0x80u && wParam <= 0xFFu && IsDBCSLeadByteEx(CP_ACP, b)) {
        s_dbcsLeadByte = b;
        return true;
    }
    return false;
}

bool ShouldSuppressKeyForIme(UINT msg, WPARAM wParam) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP) {
        return false;
    }
    return wParam == VK_PROCESSKEY || ImGuiImeController::IsComposing();
}

LRESULT CALLBACK DxLibImGuiWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!s_attached || ImGui::GetCurrentContext() == nullptr) {
        SetUseHookWinProcReturnValue(FALSE);
        return 0;
    }

    if (msg == WM_KILLFOCUS || msg == WM_INPUTLANGCHANGE) {
        s_dbcsLeadByte = 0;
    }

    if (msg == WM_NCMOUSEMOVE) {
        // Avoid injecting unscaled screen coordinates; client mouse pos is synced in logical space.
        SetUseHookWinProcReturnValue(FALSE);
        return 0;
    }

    if (msg == WM_MOUSEMOVE) {
        lParam = RemapClientMouseLParamToDrawScreen(hwnd, lParam);
    }

    LRESULT imeResult = 0;
    if (ImGuiImeController::HandleMessage(hwnd, msg, wParam, lParam, imeResult)) {
        SetUseHookWinProcReturnValue(TRUE);
        return imeResult;
    }

    if (ShouldSuppressKeyForIme(msg, wParam)) {
        const LRESULT res = CallDefaultWinProc(hwnd, msg, wParam, lParam);
        SetUseHookWinProcReturnValue(TRUE);
        return res;
    }

    if (msg == WM_CHAR && !IsWindowUnicode(hwnd) && TryHandleAnsiDbcsChar(wParam)) {
        SetUseHookWinProcReturnValue(TRUE);
        return 0;
    }

    if (const LRESULT imguiResult = ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) {
        SetUseHookWinProcReturnValue(TRUE);
        return imguiResult;
    }

    // ImGui_ImplWin32_WndProcHandler returns 0 for WM_CHAR/WM_KEYDOWN/WM_KEYUP even after consuming them.
    // Stop DxLib's default WndProc from also processing these messages while ImGui text input is active.
    if (ImGuiImeController::IsTextInputActive() &&
        (msg == WM_CHAR || msg == WM_KEYDOWN || msg == WM_KEYUP)) {
        SetUseHookWinProcReturnValue(TRUE);
        return 0;
    }

    SetUseHookWinProcReturnValue(FALSE);
    return 0;
}

} // namespace

DrawScreenScale QueryDrawScreenScale(HWND hwnd) {
    DrawScreenScale scale{};
    if (!hwnd) {
        return scale;
    }

    RECT clientRect{};
    int drawW = 0;
    int drawH = 0;
    if (!GetClientRect(hwnd, &clientRect) || GetDrawScreenSize(&drawW, &drawH) != 0) {
        return scale;
    }

    scale.clientWidth = clientRect.right - clientRect.left;
    scale.clientHeight = clientRect.bottom - clientRect.top;
    scale.drawWidth = drawW;
    scale.drawHeight = drawH;
    return scale;
}

LRESULT CallDefaultWinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    return IsWindowUnicode(hwnd)
        ? DefWindowProcW(hwnd, msg, wParam, lParam)
        : DefWindowProcA(hwnd, msg, wParam, lParam);
}

bool Attach(HWND hwnd) {
    if (!hwnd) {
        return false;
    }
    s_dbcsLeadByte = 0;
    ImGuiImeController::Attach(hwnd);
    s_attached = true;
    SetHookWinProc(DxLibImGuiWndProc);
    return true;
}

void Detach() {
    s_attached = false;
    s_dbcsLeadByte = 0;
    SetHookWinProc(nullptr);
    ImGuiImeController::Detach();
}

} // namespace ImGuiWin32Bridge
} // namespace Core3D
