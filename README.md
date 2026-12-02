# 3DMapeditor

DxLib + Dear ImGui + Assimp + nlohmann/json 製 3D ボクセルマップエディタ。

- 索引: [`docs/INDEX.md`](docs/INDEX.md)
- 設計・独自仕様: [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)

## セットアップ

DxLib（git 管理外）初回復元:

```powershell
.\scripts\restore_dxlib.ps1
```

vcpkg 依存（imgui / nlohmann-json / assimp）は CMake 構成時に `build/vcpkg_installed/` へ自動展開。

## ビルド・検証

```powershell
.\scripts\verify.ps1                 # x64-debug ビルド + 索引・行数・文字コード・フック・MD容量検証
.\scripts\verify.ps1 -FixIndex       # 索引自動更新込み
.\scripts\verify.ps1 -Configure      # CMake 再構成込み
```

出力バイナリ: `build/x64-debug/Mapeditor.exe`
