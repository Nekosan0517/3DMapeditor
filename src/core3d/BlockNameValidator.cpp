#include "core3d/BlockNameValidator.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace Core3D {
namespace BlockNameValidator {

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
        const size_t slash = normalized.find('/', pos);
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

} // namespace BlockNameValidator
} // namespace Core3D
