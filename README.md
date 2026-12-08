# 3DMapeditor

DxLib + Dear ImGui + Assimp + nlohmann/json 製 3D ボクセルマップエディタ。

- 索引: [`docs/INDEX.md`](docs/INDEX.md)
- 設計・独自仕様: [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)
- 操作マニュアル: [`docs/manual.html`](docs/manual.html)（Ver. 1.1）

## セットアップ

DxLib（git 管理外）初回復元:

```powershell
.\scripts\restore_dxlib.ps1
```

vcpkg 依存（imgui / nlohmann-json / assimp）はビルド時にマニフェストモード（`x64-windows`）で `vcpkg_installed/` へ自動展開。

## ビルド・検証

Visual Studio 2022 で `3DMapeditor.sln` を開いてビルド、または検証スクリプトを実行:

```powershell
.\scripts\verify.ps1                         # Debug|x64 MSBuild + 索引・行数・文字コード・vcxproj同期・フック・MD容量検証
.\scripts\verify.ps1 -FixIndex               # 索引自動更新込み
.\scripts\verify.ps1 -Configuration Release  # Release|x64 ビルド検証
.\scripts\verify.ps1 -Rebuild                # リビルド（-Clean でクリーン後ビルド）
```

出力バイナリ: `x64/Debug/Mapeditor.exe` / `x64/Release/Mapeditor.exe`
