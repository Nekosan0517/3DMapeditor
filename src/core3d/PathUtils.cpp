#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/PathUtils.h"

#include <algorithm>
#include <cctype>
#include <windows.h>
#include <shellapi.h>

namespace Core3D {
namespace PathUtils {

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

std::span<const char* const> GetSupportedModelExtensions() {
    static constexpr const char* kSupported[] = {
        ".fbx", ".gltf", ".glb", ".obj", ".dae", ".ply", ".stl", ".3ds"
    };
    return kSupported;
}

bool IsSupportedModelExtension(const std::filesystem::path& path) {
    const std::string ext = ToLowerAscii(PathToUtf8(path.extension()));
    for (const char* supported : GetSupportedModelExtensions()) {
        if (ext == supported) {
            return true;
        }
    }
    return false;
}

std::string BuildSupportedModelDialogFilter() {
    std::string patterns;
    for (const char* ext : GetSupportedModelExtensions()) {
        if (!patterns.empty()) {
            patterns += ';';
        }
        patterns += '*';
        patterns += ext;
    }
    std::string filter;
    filter += "3Dモデル (";
    filter += patterns;
    filter += ')';
    filter.push_back('\0');
    filter += patterns;
    filter.push_back('\0');
    filter += "すべてのファイル (*.*)";
    filter.push_back('\0');
    filter += "*.*";
    filter.push_back('\0');
    return filter;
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
