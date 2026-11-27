#pragma once
#include <string>

// Win32 のファイル選択ダイアログ (GetOpenFileNameA / GetSaveFileNameA) の薄いラッパー。
// キャンセル時は空文字列を返す。
namespace FileDialog {

constexpr const char* kCsvFilter   = "CSV Files (*.csv)\0*.csv\0All Files (*.*)\0*.*\0";
constexpr const char* kJsonFilter  = "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
constexpr const char* kModelFilter = "3D Models (*.fbx;*.gltf;*.glb;*.obj;*.dae)\0*.fbx;*.gltf;*.glb;*.obj;*.dae\0All Files (*.*)\0*.*\0";

std::string Show(bool isSave,
                 const char* filter = kCsvFilter,
                 const char* defaultName = "mapdata.csv",
                 const char* defaultExt = "csv");

} // namespace FileDialog
