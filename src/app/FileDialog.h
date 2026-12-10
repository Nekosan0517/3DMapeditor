#pragma once

#include <cstdint>
#include <string>

namespace Core3D {
enum class FileDialogKind : uint8_t;
}

// Win32 のファイル選択ダイアログ (GetOpenFileNameW / GetSaveFileNameW) ラッパー。
// 確定時は outPath に UTF-8 パスを格納して true、キャンセル時は false を返す。
namespace FileDialog {

bool Show(bool isSave, Core3D::FileDialogKind kind, std::string& outPath);

} // namespace FileDialog
