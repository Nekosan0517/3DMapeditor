#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/ImGuiImeController.h"

#include "DxLib.h"
#include "core3d/ImGuiWin32Bridge.h"
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <imm.h>
#include <imgui.h>
#include <vector>

#pragma comment(lib, "imm32.lib")

namespace Core3D {
namespace ImGuiImeController {

namespace {

using SetImeDataFn = void (*)(ImGuiContext*, ImGuiViewport*, ImGuiPlatformImeData*);

struct LogicalImeGeometry {
    double relX = 0.0;
    double relY = 0.0;
    double lineHeight = 16.0;
    bool valid = false;
};

HWND s_attachedHwnd = nullptr;
bool s_imeInputActive = false;
bool s_composing = false;
LogicalImeGeometry s_lastGeometry{};
SetImeDataFn s_prevSetImeDataFn = nullptr;

HWND ResolveTargetHwnd(const ImGuiViewport* viewport) {
    if (viewport && viewport->PlatformHandleRaw) {
        return static_cast<HWND>(viewport->PlatformHandleRaw);
    }
    if (s_attachedHwnd) {
        return s_attachedHwnd;
    }
    return GetMainWindowHandle();
}

void EnsureImeContextAttached(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    if (HIMC himc = ImmGetContext(hwnd)) {
        ImmReleaseContext(hwnd, himc);
        return;
    }
    ImmAssociateContextEx(hwnd, nullptr, IACE_DEFAULT);
}

void CancelAndCloseIme(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    if (HIMC himc = ImmGetContext(hwnd)) {
        ImmNotifyIME(himc, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
        if (ImmGetOpenStatus(himc)) {
            ImmSetOpenStatus(himc, FALSE);
        }
        ImmReleaseContext(hwnd, himc);
    }
}

LogicalImeGeometry CaptureLogicalImeGeometry(
    const ImGuiViewport& viewport,
    const ImGuiPlatformImeData& data) {

    LogicalImeGeometry geom{};
    if (!std::isfinite(data.InputPos.x) || !std::isfinite(data.InputPos.y)) {
        return geom;
    }

    geom.relX = static_cast<double>(data.InputPos.x - viewport.Pos.x);
    geom.relY = static_cast<double>(data.InputPos.y - viewport.Pos.y);
    geom.lineHeight = (std::isfinite(data.InputLineHeight) && data.InputLineHeight > 0.0f)
        ? static_cast<double>(data.InputLineHeight)
        : 16.0;
    geom.valid = true;
    return geom;
}

void ApplyImeGeometry(HWND hwnd, const LogicalImeGeometry& logical) {
    if (!hwnd || !logical.valid) {
        return;
    }
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) {
        return;
    }

    double clientX = logical.relX;
    double clientY = logical.relY;
    double clientLineHeight = logical.lineHeight;
    const DrawScreenScale scale = ImGuiWin32Bridge::QueryDrawScreenScale(hwnd);
    if (scale.NeedsScaling()) {
        clientX *= scale.DrawToClientScaleX();
        clientY *= scale.DrawToClientScaleY();
        clientLineHeight *= scale.DrawToClientScaleY();
    }

    const LONG x = static_cast<LONG>(std::lround(clientX));
    const LONG y = static_cast<LONG>(std::lround(clientY));
    const LONG lineHeight = (std::max)(1L, static_cast<LONG>(std::lround(clientLineHeight)));

    COMPOSITIONFORM comp{};
    comp.dwStyle = CFS_FORCE_POSITION;
    comp.ptCurrentPos.x = x;
    comp.ptCurrentPos.y = y;
    ImmSetCompositionWindow(himc, &comp);

    CANDIDATEFORM cand{};
    cand.dwIndex = 0;
    cand.dwStyle = CFS_EXCLUDE;
    cand.ptCurrentPos.x = x;
    cand.ptCurrentPos.y = y;
    cand.rcArea.left = x;
    cand.rcArea.top = y;
    cand.rcArea.right = x;
    cand.rcArea.bottom = y + lineHeight;
    ImmSetCandidateWindow(himc, &cand);

    LOGFONTW lf{};
    lf.lfHeight = -lineHeight;
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = SHIFTJIS_CHARSET;
    lf.lfOutPrecision = OUT_DEFAULT_PRECIS;
    lf.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    lf.lfQuality = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    wcscpy_s(lf.lfFaceName, L"Yu Gothic UI");
    ImmSetCompositionFontW(himc, &lf);

    ImmReleaseContext(hwnd, himc);
}

void SyncImeInputState(HWND hwnd, bool active) {
    if (!hwnd) {
        return;
    }
    if (active) {
        const bool wasActive = s_imeInputActive;
        s_imeInputActive = true;
        if (!wasActive) {
            EnsureImeContextAttached(hwnd);
        }
        return;
    }

    s_imeInputActive = false;
    // Never cancel an active composition while the user is committing text;
    // deferred close happens in WM_IME_ENDCOMPOSITION if focus already left.
    if (!s_composing) {
        CancelAndCloseIme(hwnd);
    }
}

bool CommitAnsiImeResultStringUtf16(HWND hwnd) {
    HIMC himc = ImmGetContext(hwnd);
    if (!himc) {
        return false;
    }

    bool committed = false;
    const LONG byteLen = ImmGetCompositionStringW(himc, GCS_RESULTSTR, nullptr, 0);
    if (byteLen > 0) {
        std::vector<wchar_t> buf(static_cast<size_t>(byteLen) / sizeof(wchar_t));
        const LONG copied = ImmGetCompositionStringW(
            himc, GCS_RESULTSTR, buf.data(), static_cast<DWORD>(byteLen));
        if (copied > 0) {
            const size_t charCount = static_cast<size_t>(copied) / sizeof(wchar_t);
            ImGuiIO& io = ImGui::GetIO();
            for (size_t i = 0; i < charCount; ++i) {
                if (buf[i] != L'\0') {
                    io.AddInputCharacterUTF16(static_cast<ImWchar16>(buf[i]));
                    committed = true;
                }
            }
        }
    }

    ImmReleaseContext(hwnd, himc);
    return committed;
}

void OnPlatformSetImeData(ImGuiContext* ctx, ImGuiViewport* viewport, ImGuiPlatformImeData* data) {
    (void)ctx;
    if (!viewport || !data) {
        return;
    }
    HWND hwnd = ResolveTargetHwnd(viewport);
    if (data->WantVisible) {
        SyncImeInputState(hwnd, true);
        s_lastGeometry = CaptureLogicalImeGeometry(*viewport, *data);
        ApplyImeGeometry(hwnd, s_lastGeometry);
    } else {
        s_lastGeometry.valid = false;
        SyncImeInputState(hwnd, false);
    }
}

} // namespace

void Attach(HWND hwnd) {
    s_attachedHwnd = hwnd;
    s_imeInputActive = false;
    s_composing = false;
    s_lastGeometry = {};

    ImGuiPlatformIO& platformIo = ImGui::GetPlatformIO();
    s_prevSetImeDataFn = platformIo.Platform_SetImeDataFn;
    platformIo.Platform_SetImeDataFn = OnPlatformSetImeData;

    EnsureImeContextAttached(hwnd);
    CancelAndCloseIme(hwnd);
}

void Detach() {
    if (ImGui::GetCurrentContext() != nullptr) {
        ImGuiPlatformIO& platformIo = ImGui::GetPlatformIO();
        if (platformIo.Platform_SetImeDataFn == OnPlatformSetImeData) {
            platformIo.Platform_SetImeDataFn = s_prevSetImeDataFn;
        }
    }
    if (HWND hwnd = s_attachedHwnd ? s_attachedHwnd : GetMainWindowHandle()) {
        ImmAssociateContextEx(hwnd, nullptr, IACE_DEFAULT);
    }
    s_attachedHwnd = nullptr;
    s_imeInputActive = false;
    s_composing = false;
    s_lastGeometry = {};
    s_prevSetImeDataFn = nullptr;
}

bool IsComposing() {
    return s_composing;
}

bool IsTextInputActive() {
    if (s_imeInputActive) {
        return true;
    }
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantTextInput;
}

bool HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& outResult) {
    switch (msg) {
        case WM_IME_SETCONTEXT:
        case WM_IME_NOTIFY:
        case WM_IME_REQUEST:
        case WM_IME_CHAR: {
            outResult = ImGuiWin32Bridge::CallDefaultWinProc(hwnd, msg, wParam, lParam);
            return true;
        }
        case WM_IME_STARTCOMPOSITION: {
            if (!IsTextInputActive()) {
                s_composing = false;
                CancelAndCloseIme(hwnd);
                outResult = 0;
                return true;
            }
            s_composing = true;
            ApplyImeGeometry(hwnd, s_lastGeometry);
            outResult = ImGuiWin32Bridge::CallDefaultWinProc(hwnd, msg, wParam, lParam);
            return true;
        }
        case WM_IME_COMPOSITION: {
            if (!IsTextInputActive() && !s_composing) {
                outResult = 0;
                return true;
            }
            // For Unicode windows (DxLib 3.x default), let DefWindowProcW emit
            // WM_IME_CHAR -> WM_CHAR (UTF-16) into ImGui_ImplWin32_WndProcHandler.
            // Only ANSI windows need manual UTF-16 extraction from GCS_RESULTSTR.
            if (!IsWindowUnicode(hwnd) && (lParam & GCS_RESULTSTR) != 0) {
                if (CommitAnsiImeResultStringUtf16(hwnd)) {
                    lParam &= ~static_cast<LPARAM>(GCS_RESULTSTR);
                }
            }
            outResult = ImGuiWin32Bridge::CallDefaultWinProc(hwnd, msg, wParam, lParam);
            return true;
        }
        case WM_IME_ENDCOMPOSITION: {
            s_composing = false;
            outResult = ImGuiWin32Bridge::CallDefaultWinProc(hwnd, msg, wParam, lParam);
            if (!IsTextInputActive()) {
                CancelAndCloseIme(hwnd);
            }
            return true;
        }
        default:
            return false;
    }
}

} // namespace ImGuiImeController
} // namespace Core3D
