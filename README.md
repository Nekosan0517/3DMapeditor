# 3DMapeditor

DxLib + Dear ImGui + Assimp + nlohmann/json を用いた 2D/3D マップエディタです。

- ディレクトリ構成・目的別のファイル索引: [`docs/INDEX.md`](docs/INDEX.md)
- 設計・規約: [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)

## セットアップ

DxLib（NuGet パッケージ）は git 管理外です。初回のみ復元してください。

```powershell
.\scripts\restore_dxlib.ps1
```

vcpkg の依存（imgui / nlohmann-json / assimp）は CMake 構成時に `build/vcpkg_installed/` へ自動インストールされます。

## ビルドと実行

VS Code のタスク（`.vscode/tasks.json`）または Visual Studio 2022 の Developer Command Prompt から CMake Preset を使ってビルドします。

```bat
cmake --preset x64-debug
cmake --build --preset x64-debug
```

実行バイナリは `build/x64-debug/Mapeditor.exe` に出力されます。作業ディレクトリはリポジトリルート（`assets/Images/` が参照できる位置）で実行してください。

## 索引の更新

ソースファイルの追加・移動・関数の追加/削除後は `docs/SYMBOL_INDEX.md` を再生成してください。

```powershell
.\scripts\generate_index.ps1          # 再生成
.\scripts\generate_index.ps1 -Check   # 最新か検証のみ（古ければ exit 1）
```
