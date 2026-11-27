# 3DMapeditor アーキテクチャ概要 (`docs/ARCHITECTURE.md`)

> ファイル単位の行数・シンボル位置は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) を参照（本書には書かない＝陳腐化防止）。

## 1. 全体構成

既存の **2Dマップエディタ層 (`app` / `editor` / `render` / `map`)** をベースに、3D化のための **Core3D 層 (`core3d`)** を段階的に統合している C++20 / DxLib / Dear ImGui アプリケーションです。

```mermaid
flowchart TD
    app["src/app/ (Win, Config, InputManager, Camera, HudOverlay, VoxelToolsPanel, FileDialog)"]
    editor["src/editor/ (Edit, EditorState, BlockActionHandler, Command, HistoryManager)"]
    render["src/render/ (EditorRenderer*, ImageManager, TextureAtlas, AssetCatalog)"]
    map["src/map/ (Map, MapLoad, MapOutput)"]
    core3d["src/core3d/ (VoxelTypes, VoxelMap, ModelLoader, MapJsonSerializer, ImGuiManager)"]

    app --> editor
    app --> render
    app --> map
    app --> core3d
    editor --> map
    editor --> app
    render --> map
    render --> editor
    render --> app
    core3d --> map
```

`EditorRenderer` は 1 クラスを 3 ファイルに分割しています：`EditorRenderer.cpp`（チャンクキャッシュ・レイヤー描画・`Draw` エントリ）、`EditorRendererOverlay.cpp`（グリッド/カーソル/選択/プレビュー/フラグ）、`EditorRendererMinimap.cpp`（ミニマップ）。

## 2. ビルド・依存ライブラリ

- **ビルド**: CMake 3.21+ (`CMakeLists.txt` + `CMakePresets.json`) + Ninja + MSVC (`cl.exe`, C++20, `/utf-8`)
- **DxLib**: `packages/DxLib.vc.3.2.4.3/build/native`（NuGet。git 管理外、`scripts/restore_dxlib.ps1` で復元。Direct3D 11 で初期化）
- **vcpkg** (`vcpkg.json`): Dear ImGui (`dx11-binding`, `win32-binding`)、nlohmann/json、Assimp。インストール先は `build/vcpkg_installed/`

## 3. メインループ (`src/app/Win.cpp`)

1. **初期化**: Direct3D 11 指定 → `DxLib_Init()` → `Core3D::ImGuiManager::Init()` → `Camera/Edit/Map::Init()` → `LoadAllAssets()`（`AssetCatalog` → `ImageManager::BuildAtlas()`）
2. **更新**: `ImGuiManager::BeginFrame()` → `InputManager::Update()` → ImGui がマウスを掴んでいなければ `Camera::Update()` / `Edit::Update()` → `HandleCsvShortcuts()`（F5/F9）→ `HandleBackgroundShortcuts()`（1-5）
3. **描画**: `EditorRenderer::Draw()` → `HudOverlay::Draw()` → `VoxelToolsPanel::Draw()` → `ImGuiManager::EndFrameAndRender()` → `ScreenFlip()`

## 4. コーディング規約

- **文字コード**: 全ソースは **UTF-8（BOMなし）**。MSVC には `/utf-8` を指定済み。
- **インクルード**: 自プロジェクトのヘッダは必ず `src/` 相対（例: `#include "core3d/VoxelMap.h"`）。CMake のインクルードパスは `src/` のみなので、ファイル名だけの `#include` はビルドエラーになる。
- **文字列リテラル**: DxLib は `_MBCS`（Shift-JIS 想定）で動作しているため、画面表示する文字列リテラルは現状 ASCII のみ。日本語を表示する場合は `SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)` の導入を先に検討すること。

## 5. 今後の分割候補

- `src/editor/Edit.cpp`: コピー/カット/貼付 (`HandleCopy`〜`HandlePaste`) をクリップボード担当に分離可能
- `src/editor/BlockActionHandler.cpp`: `HandleMouseInput()` が長大（配置/削除/選択/移動を分岐で処理）
