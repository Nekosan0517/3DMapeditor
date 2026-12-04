#include "app/FileDialog.h"
#include "DxLib.h"
#include <windows.h>
#include <commdlg.h>
#include <vector>

namespace FileDialog {

namespace {

std::wstring Utf8ToWide(const char* text) {
    if (!text || text[0] == '\0') {
        return {};
    }
    const int len = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (len <= 1) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), len);
    return wide;
}

std::vector<wchar_t> Utf8FilterToWide(const char* filter) {
    std::vector<wchar_t> result;
    if (!filter) {
        return result;
    }
    const char* p = filter;
    while (*p != '\0') {
        std::wstring segment = Utf8ToWide(p);
        result.insert(result.end(), segment.begin(), segment.end());
        result.push_back(L'\0');
        while (*p != '\0') {
            ++p;
        }
        ++p;
    }
    result.push_back(L'\0');
    return result;
}

std::string WideToAcp(const wchar_t* text) {
    if (!text || text[0] == L'\0') {
        return {};
    }
    const int len = WideCharToMultiByte(CP_ACP, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) {
        return {};
    }
    std::string narrow(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_ACP, 0, text, -1, narrow.data(), len, nullptr, nullptr);
    return narrow;
}

} // namespace

std::string Show(bool isSave, const char* filter, const char* defaultName, const char* defaultExt) {
    OPENFILENAMEW ofn{};
    wchar_t szFile[MAX_PATH] = {};
    const std::wstring wideDefaultName = Utf8ToWide(defaultName);
    if (!wideDefaultName.empty()) {
        wcsncpy_s(szFile, wideDefaultName.c_str(), _TRUNCATE);
    }

    const std::vector<wchar_t> wideFilter = Utf8FilterToWide(filter);
    const std::wstring wideDefaultExt = Utf8ToWide(defaultExt);

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetMainWindowHandle();
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = wideFilter.empty() ? nullptr : wideFilter.data();
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = wideDefaultExt.empty() ? nullptr : wideDefaultExt.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (isSave) {
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
        if (GetSaveFileNameW(&ofn) == TRUE) {
            return WideToAcp(ofn.lpstrFile);
        }
    }
    else {
        if (GetOpenFileNameW(&ofn) == TRUE) {
            return WideToAcp(ofn.lpstrFile);
        }
    }

    return "";
}

} // namespace FileDialog
