#pragma once

#include <filesystem>
#include <span>
#include <string>

namespace Core3D {
namespace PathUtils {

std::wstring Utf8ToWide(const std::string& utf8);
std::string WideToUtf8(const std::wstring& wide);

std::filesystem::path PathFromUtf8(const std::string& utf8);
std::string PathToUtf8(const std::filesystem::path& path);

// Returns the directory containing the running executable (.exe).
std::filesystem::path GetExecutableDirectory();

// Converts an existing filesystem path to Windows 8.3 short path when available (fallback for ASCII-only APIs).
std::string GetShortAsciiPath(const std::filesystem::path& path);

// Normalizes relative path separators to forward slashes ('/') as UTF-8.
std::string NormalizeRelativeSlashPath(const std::filesystem::path& relPath);

// ASCII case-insensitive string helpers shared across asset & scanner modules.
std::string ToLowerAscii(std::string text);
bool EndsWithCaseInsensitive(const std::string& value, const std::string& suffix);

// Canonical list of supported external 3D model extensions (lowercase with leading '.').
std::span<const char* const> GetSupportedModelExtensions();
bool IsSupportedModelExtension(const std::filesystem::path& path);
// Builds a Win32 file-dialog filter string (embedded NULs; c_str() supplies the final NUL).
std::string BuildSupportedModelDialogFilter();

// Opens the specified directory in Windows Explorer.
bool OpenFolderInExplorer(const std::filesystem::path& dir);

} // namespace PathUtils
} // namespace Core3D
