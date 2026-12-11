# 3DMapeditor アーキテクチャ要点

> 行数・シンボル位置は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) / [`docs/index/`](index/) 参照。

## 依存構造

```mermaid
flowchart TD
    app["src/app/ (Win, GpuSelector, Config, FileDialog)"]
    ui["src/core3d/ UI (WorkspaceUI, VoxelEditorUI, BlockEditorUI, ImGuiWidgets, EditorPanelSections, EditorHudOverlay)"]
    ctrl["src/core3d/ Workspace & Editor (EditorWorkspace, BlockEditorSession, EditorInputState, VoxelEditor3D 11-TU)"]
    edit["src/core3d/ Edit (VoxelSelection, VoxelHistory, VoxelOperations)"]
    data["src/core3d/ Data & Assets (VoxelTypes, VoxelBounds, VoxelOrientation, VoxelMap, BlockRegistry, JsonFileIO, VoxelBlockAsset, UserBlockScanner/Manager, BlockNameValidator, PathUtils, MapJsonSerializer)"]
    gfx["src/core3d/ Rendering (VoxelFaceTable, GpuMeshBuffer, DxRenderUtil, VoxelTransform, BlockVisualResolver, VoxelRenderer3D 2-TU, VoxelChunkMeshBuilder/Cache, VoxelBlockMeshBuilder, VoxelGridRenderer, Camera3D, VoxelRaycast, ModelData/Loader/Renderer/Cache, VoxelRotateGizmo 2-TU, ImGuiManager)"]

    app --> ui
    app --> ctrl
    app --> gfx
    ui --> ctrl
    ui --> data
    ctrl --> edit
    ctrl --> data
    ctrl --> gfx
    edit --> data
    gfx --> data
```

- **単方向 UI 依存**: `Win.cpp` → `WorkspaceUI` → `EditorWorkspace` / `VoxelEditorUI` / `BlockEditorUI`（循環依存なし）。共通 UI は `ImGuiWidgets`（世代キャッシュ付カテゴリ一覧）・`EditorPanelSections`・`EditorHudOverlay` に分離
- **ワークスペース・編集**: `EditorWorkspace` が `BlockRegistry` / `ModelCache` / `UserBlockManager` と 2 つの `VoxelEditor3D`（マップ編集・ブロック編集）、および `BlockEditorSession` を統括
- **`VoxelEditor3D` (11 TU)**: `VoxelEditor3D.cpp` / `VoxelEditorState.cpp` / `VoxelEditorMode.cpp` / `VoxelEditorRender.cpp` / `VoxelEditorShortcuts.cpp` / `VoxelEditorInput.cpp` / `VoxelEditorActions.cpp` / `VoxelEditorRotateOps.cpp` / `VoxelEditorFillOps.cpp` / `VoxelEditorClipboard.cpp` / `VoxelEditorBulkOps.cpp`（フレーム入力は `EditorInputState` に集約）
- **純データ層と描画層の分離**: `VoxelTypes.h` / `VoxelBounds` / `VoxelOrientation` / `VoxelMap` は DxLib 非依存。ワールド座標変換は `VoxelTransform.h`、描画プリミティブは `VoxelFaceTable` / `GpuMeshBuffer` / `DxRenderUtil`、3D モデルは `ModelData` / `ModelLoader` / `ModelRenderer` に分離

## メインループ (`src/app/Win.cpp`)

1. 初期化: `GpuSelector::SelectBestD3D11AdapterIndex()` で高性能 GPU 選択 → Direct3D 11 指定 → `DxLib_Init()` → `ImGuiManager::Init()`（失敗時終了） → `EditorWorkspace` 生成（起動時に `<exe>/user_blocks/` 自動生成・再帰スキャン）
2. フレーム: `ImGuiManager::BeginFrame()` → `workspace.Update()` → `ClearDrawScreen()` → `workspace.RenderScene()` → `WorkspaceUI::Render()` → `ImGuiManager::EndFrameAndRender()` → `ScreenFlip()`
3. 終了: `VoxelRenderer3D::Shutdown()` → `ImGuiManager::Shutdown()` → `DxLib_End()`

## 独自仕様・ビルド制約（コードから推測しにくい点）

- **ビルド系**: Visual Studio 2022（`3DMapeditor.sln` / `Mapeditor.vcxproj`, Toolset `v143`）/ MSBuild / MSVC C++20（`/utf-8`）。`msbuild` / `git` は PATH 未登録のため `.\scripts\verify.ps1` / `.\scripts\git.cmd` 必須
- **DxLib / 文字コード**: DxLib は `packages/DxLib.vc.3.2.4.3/build/native`（git 管理外、`.\scripts\restore_dxlib.ps1` で復元＋CP932 ヘッダを UTF-8 へ変換）。`SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)` + `GetWindowsDirectoryW` 基準の ImGui 日本語フォント読込。ファイル入出力・ディレクトリ走査は `PathUtils` の UTF-8 ⇔ Wide 変換経由
- **ユーザーブロック配布仕様**: `<exe>/user_blocks/` 配下（サブフォルダ再帰）の `*.vblock.json` と外部 3D モデルを `UserBlockScanner` がスタンプ/定義キャッシュ付きで自動スキャン（保存時は単一ファイル差分更新）。マップ JSON には絶対パスを書かずポータブル ID（`user_voxel:...` / `user_model:...`）で参照
- **vcpkg**: `vcpkg.json`（ImGui DX11/Win32, nlohmann/json, Assimp）はマニフェストモード（`x64-windows`）で `vcpkg_installed/` へ自動展開、依存 DLL を `x64/Debug/`・`x64/Release/` へ自動配置
- **インクルードパス**: `src/` のみ登録（ファイル名単体 `#include` はビルドエラー）
- **編集履歴原則**: `VoxelMap` 変更は `VoxelBatchCommand` + `VoxelHistory::Execute()`（エディタ内では `CommitMapMutations` / `CommitStateChange`）経由必須
- **大量ブロック描画・ライティング・レイキャスト最適化**: `VoxelMap` の 16×16×16 ビットセット空間索引・`unordered_set` dirty 追跡・一括ロード (`LoadBlockBulk`) を用い、`VoxelChunkMeshBuilder` / `VoxelChunkRenderCache` で 18³ パディング配列による O(1) 6面カリング・`ResolveBlockVisualRef` ゼロコピー参照・向き矢印統合済みの `GpuMeshBuffer` 常駐バッファを構築（枠線テクスチャで追加ドローコール 0、チャンク単位フラスタムカリング、`VoxelRaycast.cpp` で 3D DDA 化）。ライティングは `VoxelLightGrid`（固定 3D 配列＋世代番号 Dijkstra・距離先行 LOS・光源なし時再構築スキップ）＋`VoxelLightRooms`（閉空間 BFS 分離）＋`VoxelLightBaker::BakeSolidCubeFace` 高速パスで処理。自作ブロック (`UserVoxel`) は `VoxelBlockMeshBuilder` で 2D Greedy Meshing＋外周 6 面不透明マスク／7 パート分割し、24 姿勢 LUT (`VoxelOrientation`) 対応のブロック間面カリングと 1024 頂点以下のチャンク統合／共有 GPU バッファ描画を適用。動的プレビュー/ギズモは `DynamicMeshBatch` の再利用バッファで毎フレーム確保を回避

## 拡張ポイント

- `IVoxelCommand` 派生による専用コマンド追加（置換・一括塗装など）
- `VoxelOperations` への新 `VoxelFillShape` 追加（斜面・階段・円柱・球体）
- `VoxelChunkMeshBuilder` 内の同色平面 Greedy Meshing 化・大規模編集時のチャンク再構築タイムスライス化
