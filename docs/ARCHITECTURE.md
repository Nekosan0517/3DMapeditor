# 3DMapeditor アーキテクチャ要点

> 行数・シンボル位置は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) / [`docs/index/`](index/) 参照。

## 依存構造

```mermaid
flowchart TD
    app["src/app/ (Win, Config, FileDialog)"]
    ctrl["src/core3d/ Control & UI (VoxelEditor3D 7-TU, VoxelEditorUI)"]
    edit["src/core3d/ Edit (VoxelSelection, VoxelHistory, VoxelOperations)"]
    data["src/core3d/ Data & I/O (VoxelMap, VoxelTypes, BlockRegistry, MapJsonSerializer)"]
    gfx["src/core3d/ Rendering (VoxelRenderer3D, VoxelGridRenderer, Camera3D, ModelLoader, ModelCache, ImGuiManager)"]

    app --> ctrl
    app --> gfx
    ctrl --> edit
    ctrl --> data
    ctrl --> gfx
    edit --> data
    gfx --> data
```

- `VoxelEditor3D` 実装は 7 TU に分割（`VoxelEditor3D.cpp` / `VoxelEditorRender.cpp` / `VoxelEditorShortcuts.cpp` / `VoxelEditorInput.cpp` / `VoxelEditorActions.cpp` / `VoxelEditorFillOps.cpp` / `VoxelEditorBulkOps.cpp`）

## メインループ (`src/app/Win.cpp`)

1. 初期化: Direct3D 11 指定 → `DxLib_Init()` → `ImGuiManager::Init()` → `VoxelEditor3D` 生成
2. フレーム: `ImGuiManager::BeginFrame()` → `Update()` → `ClearDrawScreen()` → `RenderScene()` → `RenderUI()` → `ImGuiManager::EndFrameAndRender()` → `ScreenFlip()`
3. 終了: `ImGuiManager::Shutdown()` → `DxLib_End()`

## 独自仕様・ビルド制約（コードから推測しにくい点）

- **ビルド系**: CMake 3.21+ / Ninja / MSVC C++20 (`/utf-8`)。`cmake` / `git` は PATH 未登録のため `.\scripts\verify.ps1` / `.\scripts\git.cmd` 必須
- **日本語 Windows + Ninja 回避**: `/utf-8` 下での `/showIncludes` 文字化け対策として `CMakeLists.txt` で `CMAKE_CL_SHOWINCLUDES_PREFIX` を補正済み
- **DxLib / 文字コード**: DxLib は `packages/DxLib.vc.3.2.4.3/build/native`（git 管理外、`.\scripts\restore_dxlib.ps1` で復元）。`SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)` + ImGui 日本語フォント読込済み
- **vcpkg**: `vcpkg.json`（ImGui DX11/Win32, nlohmann/json, Assimp）は `build/vcpkg_installed/` へ自動展開
- **インクルードパス**: `src/` のみ登録（ファイル名単体 `#include` はビルドエラー）
- **編集履歴原則**: `VoxelMap` 変更は `VoxelBatchCommand` + `VoxelHistory::Execute()` 経由必須

## 拡張ポイント

- `IVoxelCommand` 派生による専用コマンド追加（選択移動・スポイト・置換）
- `VoxelOperations` への新 `VoxelFillShape` 追加（斜面・階段・円柱・球体）
- `VoxelMap::ConsumeDirtyChunks()` 利用のチャンク単位メッシュ結合描画最適化
