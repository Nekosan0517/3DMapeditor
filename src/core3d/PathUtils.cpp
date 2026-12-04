#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/PathUtils.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <sstream>
#include <vector>
#include <windows.h>
#include <shellapi.h>

namespace Core3D {
namespace PathUtils {

namespace {

bool IsWindowsReservedDeviceName(const std::string& segment) {
    std::string upper;
    upper.reserve(segment.size());
    for (unsigned char c : segment) {
        if (c == '.') {
            break;
        }
        upper.push_back(static_cast<char>(std::toupper(c)));
    }
    static constexpr std::array<const char*, 22> kReserved = {
        "CON", "PRN", "AUX", "NUL",
        "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
        "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"
    };
    return std::find(kReserved.begin(), kReserved.end(), upper) != kReserved.end();
}

bool ValidatePathSegment(const std::string& segment, const char* label, std::string* outReason) {
    if (segment.empty()) {
        if (outReason) {
            *outReason = std::string(label) + "が空です";
        }
        return false;
    }
    if (segment == "." || segment == "..") {
        if (outReason) {
            *outReason = std::string(label) + "に '.' や '..' は使えません";
        }
        return false;
    }
    if (segment.back() == ' ' || segment.back() == '.') {
        if (outReason) {
            *outReason = std::string(label) + "の末尾にスペースやピリオドは使えません";
        }
        return false;
    }
    for (unsigned char c : segment) {
        if (c < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' ||
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            if (outReason) {
                *outReason = std::string(label) + "に使用できない文字が含まれています (\\ / : * ? \" < > |)";
            }
            return false;
        }
    }
    if (IsWindowsReservedDeviceName(segment)) {
        if (outReason) {
            *outReason = std::string(label) + "にWindows予約名は使えません";
        }
        return false;
    }
    return true;
}

std::string TrimAsciiSpaces(const std::string& text) {
    size_t start = 0;
    while (start < text.size() && (text[start] == ' ' || text[start] == '\t')) {
        ++start;
    }
    size_t end = text.size();
    while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t')) {
        --end;
    }
    return text.substr(start, end - start);
}

} // namespace

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int len = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), len);
    return wide;
}

std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int len = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) {
        return {};
    }
    std::string utf8(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), len, nullptr, nullptr);
    return utf8;
}

std::filesystem::path PathFromUtf8(const std::string& utf8) {
    return std::filesystem::path(Utf8ToWide(utf8));
}

std::string PathToUtf8(const std::filesystem::path& path) {
    return WideToUtf8(path.wstring());
}

std::filesystem::path GetExecutableDirectory() {
    std::wstring buffer(MAX_PATH, L'\0');
    while (true) {
        const DWORD len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (len == 0) {
            return std::filesystem::current_path();
        }
        if (len < buffer.size()) {
            buffer.resize(len);
            return std::filesystem::path(buffer).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
}

std::string GetShortAsciiPath(const std::filesystem::path& path) {
    const std::wstring wide = path.wstring();
    if (wide.empty()) {
        return {};
    }
    const DWORD needed = GetShortPathNameW(wide.c_str(), nullptr, 0);
    if (needed == 0) {
        return {};
    }
    std::wstring shortWide(needed, L'\0');
    const DWORD written = GetShortPathNameW(wide.c_str(), shortWide.data(), needed);
    if (written == 0) {
        return {};
    }
    shortWide.resize(written);
    return WideToUtf8(shortWide);
}

std::string NormalizeRelativeSlashPath(const std::filesystem::path& relPath) {
    std::string utf8 = PathToUtf8(relPath.lexically_normal());
    std::replace(utf8.begin(), utf8.end(), '\\', '/');
    while (utf8.size() >= 2 && utf8[0] == '.' && utf8[1] == '/') {
        utf8.erase(0, 2);
    }
    if (utf8 == ".") {
        utf8.clear();
    }
    return utf8;
}

std::string ToLowerAscii(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

bool EndsWithCaseInsensitive(const std::string& value, const std::string& suffix) {
    if (value.size() < suffix.size()) {
        return false;
    }
    const std::string tail = ToLowerAscii(value.substr(value.size() - suffix.size()));
    return tail == ToLowerAscii(suffix);
}

std::string NormalizeBlockName(const std::string& name) {
    return TrimAsciiSpaces(name);
}

bool IsValidBlockName(const std::string& name, std::string* outReason) {
    const std::string trimmed = TrimAsciiSpaces(name);
    if (trimmed.empty()) {
        if (outReason) {
            *outReason = "ブロック名を入力してください";
        }
        return false;
    }
    return ValidatePathSegment(trimmed, "ブロック名", outReason);
}

bool IsValidSubfolderPath(const std::string& subfolder, std::string* outReason) {
    const std::string trimmed = TrimAsciiSpaces(subfolder);
    if (trimmed.empty()) {
        return true;
    }
    std::string normalized = trimmed;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    if (!normalized.empty() && normalized.front() == '/') {
        if (outReason) {
            *outReason = "フォルダ名は相対パスで指定してください";
        }
        return false;
    }

    size_t pos = 0;
    while (pos <= normalized.size()) {
        size_t slash = normalized.find('/', pos);
        const std::string segment = (slash == std::string::npos)
            ? normalized.substr(pos)
            : normalized.substr(pos, slash - pos);

        if (segment.empty()) {
            if (slash == std::string::npos) {
                break; // trailing slash allowed and stripped on normalize
            }
            if (outReason) {
                *outReason = "フォルダ名に空の階層があります";
            }
            return false;
        }
        if (!ValidatePathSegment(segment, "フォルダ名", outReason)) {
            return false;
        }
        if (slash == std::string::npos) {
            break;
        }
        pos = slash + 1;
    }
    return true;
}

std::string NormalizeSubfolderInput(const std::string& subfolder) {
    std::string normalized = TrimAsciiSpaces(subfolder);
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    while (!normalized.empty() && normalized.front() == '/') {
        normalized.erase(normalized.begin());
    }
    while (!normalized.empty() && normalized.back() == '/') {
        normalized.pop_back();
    }
    return normalized;
}

bool OpenFolderInExplorer(const std::filesystem::path& dir) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) {
        std::filesystem::create_directories(dir, ec);
    }
    const std::wstring wide = dir.wstring();
    HINSTANCE result = ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(result) > 32;
}

} // namespace PathUtils
} // namespace Core3D
