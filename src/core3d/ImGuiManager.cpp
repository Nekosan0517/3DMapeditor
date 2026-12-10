#include "core3d/ImGuiManager.h"

#include "DxLib.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <cmath>
#include <d3d11.h>
#include <filesystem>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace Core3D {

bool ImGuiManager::s_initialized = false;

namespace {
LPARAM RemapClientMouseLParamToDrawScreen(HWND hWnd, LPARAM lParam) {
    RECT clientRect{};
    int drawW = 0;
    int drawH = 0;
    if (!GetClientRect(hWnd, &clientRect) ||
        GetDrawScreenSize(&drawW, &drawH) != 0 ||
        drawW <= 0 || drawH <= 0) {
        return lParam;
    }

    const int clientW = clientRect.right - clientRect.left;
    const int clientH = clientRect.bottom - clientRect.top;
    if (clientW <= 0 || clientH <= 0 || (clientW == drawW && clientH == drawH)) {
        return lParam;
    }

    const int rawX = static_cast<int>(static_cast<short>(LOWORD(lParam)));
    const int rawY = static_cast<int>(static_cast<short>(HIWORD(lParam)));
    const int scaledX = std::clamp(
        static_cast<int>(std::lround(
            static_cast<double>(rawX) * static_cast<double>(drawW) / static_cast<double>(clientW))),
        -32768, 32767);
    const int scaledY = std::clamp(
        static_cast<int>(std::lround(
            static_cast<double>(rawY) * static_cast<double>(drawH) / static_cast<double>(clientH))),
        -32768, 32767);
    return MAKELPARAM(scaledX, scaledY);
}

LRESULT CALLBACK DxLibImGuiWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!ImGuiManager::IsInitialized() || ImGui::GetCurrentContext() == nullptr) {
        SetUseHookWinProcReturnValue(FALSE);
        return 0;
    }
    if (msg == WM_NCMOUSEMOVE) {
        // Avoid injecting unscaled screen coordinates; client mouse pos is synced in logical space.
        SetUseHookWinProcReturnValue(FALSE);
        return 0;
    }
    if (msg == WM_MOUSEMOVE) {
        lParam = RemapClientMouseLParamToDrawScreen(hWnd, lParam);
    }
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
        SetUseHookWinProcReturnValue(TRUE);
        return TRUE;
    }
    SetUseHookWinProcReturnValue(FALSE);
    return 0;
}
void LoadJapaneseUiFont() {
    ImGuiIO& io = ImGui::GetIO();

    wchar_t winDirBuf[MAX_PATH] = {};
    const UINT dirLen = GetWindowsDirectoryW(winDirBuf, MAX_PATH);
    const std::filesystem::path fontsDir = (dirLen > 0 && dirLen < MAX_PATH)
        ? (std::filesystem::path(winDirBuf) / L"Fonts")
        : std::filesystem::path(L"C:\\Windows\\Fonts");

    constexpr const wchar_t* kFontCandidates[] = {
        L"YuGothM.ttc",
        L"meiryo.ttc",
        L"msgothic.ttc",
    };

    for (const wchar_t* fontName : kFontCandidates) {
        const std::filesystem::path fontPath = fontsDir / fontName;
        std::error_code ec;
        if (!std::filesystem::exists(fontPath, ec) || ec) {
            continue;
        }
        const std::string fontPathUtf8 = PathUtils::WideToUtf8(fontPath.wstring());
        if (fontPathUtf8.empty()) {
            continue;
        }
        if (io.Fonts->AddFontFromFileTTF(
                fontPathUtf8.c_str(),
                16.0f,
                nullptr,
                io.Fonts->GetGlyphRangesJapanese()) != nullptr) {
            return;
        }
    }
}

} // namespace

bool ImGuiManager::Init() {
    if (s_initialized) {
        return true;
    }

    HWND hwnd = GetMainWindowHandle();
    auto* device = static_cast<ID3D11Device*>(const_cast<void*>(GetUseDirect3D11Device()));
    auto* context = static_cast<ID3D11DeviceContext*>(const_cast<void*>(GetUseDirect3D11DeviceContext()));

    if (!hwnd || !device || !context) {
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGui::StyleColorsDark();
    LoadJapaneseUiFont();

    if (!ImGui_ImplWin32_Init(hwnd)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplDX11_Init(device, context)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    s_initialized = true;
    SetHookWinProc(DxLibImGuiWndProc);
    return true;
}

void ImGuiManager::BeginFrame() {
    if (!s_initialized) {
        return;
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();

    // Sync ImGui display size and mouse position with DxLib's logical draw screen
    // so borderless/scaled window modes never misalign UI rendering and hit-testing.
    ImGuiIO& io = ImGui::GetIO();
    int drawW = 0;
    int drawH = 0;
    if (GetDrawScreenSize(&drawW, &drawH) == 0 && drawW > 0 && drawH > 0) {
        io.DisplaySize = ImVec2(static_cast<float>(drawW), static_cast<float>(drawH));
        io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
    }

    int mx = 0;
    int my = 0;
    GetMousePoint(&mx, &my);
    io.AddMousePosEvent(static_cast<float>(mx), static_cast<float>(my));

    ImGui::NewFrame();
}

void ImGuiManager::EndFrameAndRender() {
    if (!s_initialized) {
        return;
    }
    ImGui::Render();
    RefreshDxLibDirect3DSetting();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    RefreshDxLibDirect3DSetting();
}

void ImGuiManager::Shutdown() {
    if (!s_initialized) {
        return;
    }
    s_initialized = false;
    SetHookWinProc(nullptr);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

bool ImGuiManager::IsInitialized() {
    return s_initialized;
}

bool ImGuiManager::WantCaptureMouse() {
    if (!s_initialized) {
        return false;
    }
    const ImGuiIO& io = ImGui::GetIO();
    return io.WantCaptureMouse
        || ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow)
        || ImGui::IsAnyItemHovered()
        || ImGui::IsAnyItemActive();
}

bool ImGuiManager::WantCaptureKeyboard() {
    if (!s_initialized) {
        return false;
    }
    return ImGui::GetIO().WantCaptureKeyboard;
}

} // namespace Core3D
