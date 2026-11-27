# 3DMapeditor アーキテクチャ概要 (`docs/ARCHITECTURE.md`)

> ファイル単位の行数・シンボル位置は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) を参照（本書には書かない＝陳腐化防止）。

## 1. 全体構成

**3Dボクセルエディタ層 (`core3d`)** を主軸とし、既存の **レガシー2Dマップエディタ層 (`editor` / `render` / `map`)** とモード切替で共存する C++20 / DxLib / Dear ImGui アプリケーションです。

```mermaid
flowchart TD
    app["src/app/ (Win, Config, FileDialog, InputManager, Camera, HudOverlay, VoxelToolsPanel)"]
    core3d_ctrl["src/core3d/ Controller & UI (VoxelEditor3D, VoxelEditorUI)"]
    core3d_edit["src/core3d/ Edit Logic (VoxelSelection, VoxelHistory, VoxelOperations)"]
    core3d_data["src/core3d/ Data & I/O (VoxelMap, VoxelTypes, BlockRegistry, MapJsonSerializer)"]
    core3d_gfx["src/core3d/ Rendering (VoxelRenderer3D, Camera3D, ModelLoader, ModelCache, ImGuiManager)"]
    legacy2d["src/editor/ + src/render/ + src/map/ (Legacy 2D Editor)"]

    app --> core3d_ctrl
    app --> legacy2d
    core3d_ctrl --> core3d_edit
    core3d_ctrl --> core3d_data
    core3d_ctrl --> core3d_gfx
    core3d_edit --> core3d_data
    core3d_gfx --> core3d_data
    core3d_data --> legacy2d
```

### `src/core3d/` の責務分割
- **状態・制御**: `VoxelEditor3D`（ツールモード・入力・編集アクションのオーケストレーション）
- **UI**: `VoxelEditorUI`（ImGui ツールパネル & DxLib HUD オーバーレイ）
- **選択**: `VoxelSelection`（単体／複数ブロック選択、`VoxelBounds` 3D範囲ボックス）
- **履歴**: `VoxelHistory`（`IVoxelCommand` / `VoxelBatchCommand` による原子的 Undo / Redo）
- **一括操作**: `VoxelOperations`（`VoxelClipboard` によるコピー・Y軸回転・貼付、`VoxelFillShape` による平面・立方埋め尽くし）
- **描画**: `VoxelRenderer3D`（グリッド・ボクセル・向き矢印・選択枠・ゴーストプレビュー）、`Camera3D`（オービットカメラ＋レイキャスト）
- **データ・I/O**: `VoxelMap`, `VoxelTypes`, `BlockRegistry`, `MapJsonSerializer`, `ModelLoader`, `ModelCache`

### レガシー 2D 層
`EditorRenderer` は 1 クラスを 3 ファイルに分割しています：`EditorRenderer.cpp`（チャンクキャッシュ・レイヤー描画・`Draw` エントリ）、`EditorRendererOverlay.cpp`（グリッド/カーソル/選択/プレビュー/フラグ）、`EditorRendererMinimap.cpp`（ミニマップ）。

## 2. ビルド・依存ライブラリ

- **ビルド**: CMake 3.21+ (`CMakeLists.txt` + `CMakePresets.json`) + Ninja + MSVC (`cl.exe`, C++20, `/utf-8`)
- **DxLib**: `packages/DxLib.vc.3.2.4.3/build/native`（NuGet。git 管理外、`scripts/restore_dxlib.ps1` で復元。Direct3D 11 で初期化）
- **vcpkg** (`vcpkg.json`): Dear ImGui (`dx11-binding`, `win32-binding`)、nlohmann/json、Assimp。インストール先は `build/vcpkg_installed/`

## 3. メインループ (`src/app/Win.cpp`)

1. **初期化**: Direct3D 11 指定 → `DxLib_Init()` → `Core3D::ImGuiManager::Init()` → 2D層初期化 & アセット読込 → `Core3D::VoxelEditor3D` 生成（初期モードは `Voxel3D`）
2. **更新・描画**（`EditorMode` で分岐）:
   - **`Voxel3D` モード**: `VoxelEditor3D::Update()` → `VoxelEditor3D::RenderScene()` → `VoxelEditor3D::RenderUI()`
   - **`Legacy2D` モード**: `InputManager::Update()` → `Camera/Edit::Update()` → `EditorRenderer::Draw()` → `HudOverlay::Draw()` → `VoxelToolsPanel::Draw()`
3. **フレーム確定**: `ImGuiManager::EndFrameAndRender()` → `ScreenFlip()`

## 4. コーディング規約

- **文字コード**: 全ソースは **UTF-8（BOMなし）**。MSVC には `/utf-8` を指定済み。`scripts/*.ps1` のみ Windows PowerShell 5.1 対応のため UTF-8（BOM付き）。
- **インクルード**: 自プロジェクトのヘッダは必ず `src/` 相対（例: `#include "core3d/VoxelMap.h"`）。CMake のインクルードパスは `src/` のみなので、ファイル名だけの `#include` はビルドエラーになる。
- **文字列リテラル**: DxLib は `_MBCS`（Shift-JIS 想定）で動作しているため、画面表示する文字列リテラルは現状 ASCII のみ。日本語を表示する場合は `SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)` の導入を先に検討すること。
- **3D 編集操作の原則**: `VoxelMap` を変更する編集操作は必ず `VoxelBatchCommand` 経由で `VoxelHistory::Execute()` を通すこと（Undo/Redo の一貫性を維持するため）。

## 5. 今後の拡張ポイント

- **3D 側の拡張**:
  - `VoxelBatchCommand` の他に専用コマンド（例: 選択範囲移動コマンド、スポイト／置換コマンド）を `IVoxelCommand` 派生で追加可能
  - `VoxelOperations` に斜面・階段・円柱・球体などの新しい `VoxelFillShape` を追加可能
  - `VoxelMap` の `ConsumeDirtyChunks()` を利用したチャンク単位のメッシュ結合レンダリング最適化
- **2D レガシー側の分割候補**:
  - `src/editor/Edit.cpp`: コピー/カット/貼付をクリップボード担当に分離可能
  - `src/editor/BlockActionHandler.cpp`: `HandleMouseInput()` の操作別分割
