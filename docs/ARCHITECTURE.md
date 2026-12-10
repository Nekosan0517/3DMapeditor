# 3DMapeditor アーキテクチャ要点

> 行数・シンボル位置は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) / [`docs/index/`](index/) 参照。

## 依存構造

```mermaid
flowchart TD
    app["src/app/ (Win, Config, FileDialog)"]
    ctrl["src/core3d/ Workspace & UI (EditorWorkspace 2-TU, VoxelEditor3D 8-TU, UI 3-module)"]
    edit["src/core3d/ Edit (VoxelSelection, VoxelHistory, VoxelOperations)"]
    data["src/core3d/ Data & UserBlocks (VoxelMap, VoxelTypes, BlockRegistry, VoxelBlockAsset, VoxelBlockMeshBuilder, UserBlockManager, PathUtils, MapJsonSerializer)"]
    gfx["src/core3d/ Rendering (VoxelRenderer3D 2-TU, VoxelChunkMeshBuilder/Cache, VoxelGridRenderer, Camera3D, VoxelRaycast, ModelLoader, ModelCache, ImGuiManager)"]

    app --> ctrl
    app --> gfx
    ctrl --> edit
    ctrl --> data
    ctrl --> gfx
    edit --> data
    gfx --> data
```

- `EditorWorkspace`（2 TU: `EditorWorkspace.cpp` / `EditorWorkspaceBlockOps.cpp`）が共有 `BlockRegistry` / `ModelCache` / `UserBlockManager` と完全分離された 2 つの `VoxelEditor3D`（マップ編集・ブロック編集）を統括
- `VoxelEditor3D` 実装は 9 TU に分割（`VoxelEditor3D.cpp` / `VoxelEditorMode.cpp` / `VoxelEditorRender.cpp` / `VoxelEditorShortcuts.cpp` / `VoxelEditorInput.cpp` / `VoxelEditorActions.cpp` / `VoxelEditorRotateOps.cpp` / `VoxelEditorFillOps.cpp` / `VoxelEditorBulkOps.cpp`）
- UI は共通部品 `VoxelEditorUICommon`、マップ編集 `VoxelEditorUI`、タブバー＋ブロック編集 `BlockEditorUI` に分離

## メインループ (`src/app/Win.cpp`)

1. 初期化: Direct3D 11 指定 → `DxLib_Init()` → `ImGuiManager::Init()` → `EditorWorkspace` 生成（起動時に `<exe>/user_blocks/` 自動生成・再帰スキャン）
2. フレーム: `ImGuiManager::BeginFrame()` → `workspace.Update()` → `ClearDrawScreen()` → `workspace.RenderScene()` → `workspace.RenderUI()` → `ImGuiManager::EndFrameAndRender()` → `ScreenFlip()`
3. 終了: `VoxelRenderer3D::Shutdown()` → `ImGuiManager::Shutdown()` → `DxLib_End()`

## 独自仕様・ビルド制約（コードから推測しにくい点）

- **ビルド系**: Visual Studio 2022（`3DMapeditor.sln` / `Mapeditor.vcxproj`, Toolset `v143`）/ MSBuild / MSVC C++20（`/utf-8`）。`msbuild` / `git` は PATH 未登録のため `.\scripts\verify.ps1` / `.\scripts\git.cmd` 必須
- **DxLib / 文字コード**: DxLib は `packages/DxLib.vc.3.2.4.3/build/native`（git 管理外、`.\scripts\restore_dxlib.ps1` で復元＋CP932 ヘッダを UTF-8 へ変換）。`SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)` + ImGui 日本語フォント読込済み。ファイル入出力・ディレクトリ走査は `PathUtils` の UTF-8 ⇔ Wide 変換経由
- **ユーザーブロック配布仕様**: `<exe>/user_blocks/` 配下（サブフォルダ再帰）の `*.vblock.json` と外部 3D モデルを自動スキャン。マップ JSON には絶対パスを書かずポータブル ID（`user_voxel:...` / `user_model:...`）で参照
- **vcpkg**: `vcpkg.json`（ImGui DX11/Win32, nlohmann/json, Assimp）はマニフェストモード（`x64-windows`）で `vcpkg_installed/` へ自動展開、依存 DLL を `x64/Debug/`・`x64/Release/` へ自動配置
- **インクルードパス**: `src/` のみ登録（ファイル名単体 `#include` はビルドエラー）
- **編集履歴原則**: `VoxelMap` 変更は `VoxelBatchCommand` + `VoxelHistory::Execute()` 経由必須

- **大量ブロック描画・レイキャスト最適化**: `VoxelMap` の 16×16×16 ビットセット空間索引と `ConsumeDirtyChunks()` を用い、`VoxelChunkMeshBuilder` / `VoxelChunkRenderCache` で面カリング＋向き矢印統合済みの GPU 常駐頂点/インデックスバッファを構築（枠線テクスチャで追加ドローコール 0、チャンク単位フラスタムカリング、`VoxelRaycast.cpp` で 3D DDA 化）。自作ブロック (`UserVoxel`) は `VoxelBlockMeshBuilder` で 2D Greedy Meshing＋外周 6 面不透明マスク／7 パート分割し、24 姿勢対応のブロック間面カリングと共有 GPU バッファ描画（低ポリのみチャンク統合）を適用。起動時は `Win.cpp` で DXGI (`IDXGIFactory6` 優先＋VRAM フォールバック) と Optimus/PowerXpress ヒントにより高性能 GPU を自動選択

## 拡張ポイント

- `IVoxelCommand` 派生による専用コマンド追加（選択移動・スポイト・置換）
- `VoxelOperations` への新 `VoxelFillShape` 追加（斜面・階段・円柱・球体）
- `VoxelChunkMeshBuilder` 内の同色平面 Greedy Meshing 化・大規模編集時のチャンク再構築タイムスライス化
