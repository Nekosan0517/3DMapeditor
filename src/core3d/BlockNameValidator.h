#pragma once

#include <string>

namespace Core3D {
namespace BlockNameValidator {

// Trims leading/trailing ASCII whitespace from a block name.
std::string NormalizeBlockName(const std::string& name);

// Validates a user-entered block name for use as a Windows filename stem (Japanese UTF-8 allowed).
bool IsValidBlockName(const std::string& name, std::string* outReason = nullptr);

// Validates a user-entered relative subfolder path (empty is allowed; '/' or '\' segments supported).
bool IsValidSubfolderPath(const std::string& subfolder, std::string* outReason = nullptr);

// Splits and normalizes a valid subfolder path into canonical '/' separated UTF-8 (no leading/trailing slash).
std::string NormalizeSubfolderInput(const std::string& subfolder);

} // namespace BlockNameValidator
} // namespace Core3D
