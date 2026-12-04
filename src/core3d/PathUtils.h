#pragma once

#include <filesystem>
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

// Validates a user-entered block name for use as a Windows filename stem (Japanese UTF-8 allowed).
std::string NormalizeBlockName(const std::string& name);
bool IsValidBlockName(const std::string& name, std::string* outReason = nullptr);

// Validates a user-entered relative subfolder path (empty is allowed; '/' or '\' segments supported).
bool IsValidSubfolderPath(const std::string& subfolder, std::string* outReason = nullptr);

// Splits and normalizes a valid subfolder path into canonical '/' separated UTF-8 (no leading/trailing slash).
std::string NormalizeSubfolderInput(const std::string& subfolder);

// Opens the specified directory in Windows Explorer.
bool OpenFolderInExplorer(const std::filesystem::path& dir);

} // namespace PathUtils
} // namespace Core3D
