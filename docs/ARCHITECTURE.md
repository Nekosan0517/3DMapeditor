# 3DMapeditor アーキテクチャ要点

> 行数・シンボル位置は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) / [`docs/index/`](index/) 参照。

## 依存構造

```mermaid
flowchart TD
    app["src/app/ (Win, Config, FileDialog)"]
    ui["src/core3d/ UI (WorkspaceUI, VoxelEditorUI, BlockEditorUI, ImGuiWidgets, EditorPanelSections, EditorHudOverlay)"]
    ctrl["src/core3d/ Workspace & Editor (EditorWorkspace, BlockEditorSession, EditorInputState, EditorKey, PlatformInput, VoxelEditor3D 11-TU)"]
    edit["src/core3d/ Edit (VoxelSelection, VoxelHistory, VoxelOperations)"]
    data["src/core3d/ Data & Math (Math3D[GLM], VoxelTypes, VoxelBounds, VoxelOrientation, VoxelMap, BlockRegistry, JsonFileIO, VoxelBlockAsset, UserBlockScanner/Manager, BlockNameValidator, PathUtils, MapJsonSerializer)"]
    gfx["src/core3d/ Rendering (GpuDevice, GpuShaders, RenderQueue3D, RenderUtil3D, VoxelFaceTable, GpuMeshBuffer, VoxelTransform, BlockVisualResolver, VoxelRenderer3D 2-TU, VoxelChunkMeshBuilder/Cache, VoxelBlockMeshBuilder, VoxelGridRenderer, Camera3D, VoxelRaycast, ModelData/Loader/Renderer/Cache, VoxelRotateGizmo 2-TU, ImGuiManager)"]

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
- **純データ層と描画層の分離**: `Math3D.h`（GLM 左手系・Z=[0,1]）/ `VoxelTypes.h` / `VoxelBounds` / `VoxelOrientation` / `VoxelMap` は GPU 非依存。ワールド座標変換は `VoxelTransform.h`、SDL_GPU (D3D12) 描画基盤は `GpuDevice` / `GpuShaders` / `RenderQueue3D` / `RenderUtil3D` / `GpuMeshBuffer`、3D モデルは `ModelData` / `ModelLoader` / `ModelRenderer` に分離

## メインループ (`src/app/Win.cpp`)

1. 初期化: `GpuDevice::Init()`（SDL3 リサイズ可能・高 DPI ウィンドウ＋`SDL_GPU` D3D12 デバイス生成）→ `GpuShaders::Init()`（HLSL SM 5.1 → DXBC コンパイル＆共有テクスチャ生成）→ `ImGuiManager::Init()`（SDL3 + SDL_GPU3 バックエンド）→ `EditorWorkspace` 生成（起動時に `<exe>/user_blocks/` 自動生成・再帰スキャン）
2. フレーム（2 フェーズ描画）: `SDL_PollEvent`（`ImGuiManager::ProcessEvent` + `PlatformInput::ProcessEvent`）→ `ImGuiManager::BeginFrame()` → `workspace.Update()` → `RenderQueue3D::ClearFrame()` → `workspace.RenderScene()`（コマンド記録）→ `WorkspaceUI::Render()` → `ImGuiManager::EndFrame()` → CopyPass（`RenderQueue3D::UploadFrameData` + `ImGuiManager::PrepareDrawData`）→ 3D RenderPass（Color/Depth Clear + `ExecuteRenderPass`）→ ImGui RenderPass（Color Load + `RenderDrawData`）→ `SDL_SubmitGPUCommandBuffer`
3. 終了: `GpuDevice::WaitIdle()` → `workspace` 破棄 → `VoxelRenderer3D::Shutdown()` → `ImGuiManager::Shutdown()` → `GpuShaders::Shutdown()` → `GpuDevice::Shutdown()`

## 独自仕様・ビルド制約（コードから推測しにくい点）

- **ビルド系**: Visual Studio 2022（`3DMapeditor.sln` / `Mapeditor.vcxproj`, Toolset `v143`）/ MSBuild / MSVC C++20（`/utf-8`, `GLM_FORCE_LEFT_HANDED`, `GLM_FORCE_DEPTH_ZERO_TO_ONE`）。`msbuild` / `git` は PATH 未登録のため `.\scripts\verify.ps1` / `.\scripts\git.cmd` 必須
- **グラフィックス / 入力 / 文字コード**: SDL3 + SDL_GPU（Windows 内部 Direct3D 12、HLSL `vs_5_1`/`ps_5_1` を `d3dcompiler.lib` で起動時 DXBC コンパイル、レジスタ規約 VS:`space0/1`・PS:`space2/3`）。日本語 IME・高 DPI は SDL3 + `imgui_impl_sdl3` 標準処理、`GetWindowsDirectoryW` 基準の日本語フォント読込。ファイル入出力・ディレクトリ走査は `PathUtils` の UTF-8 ⇔ Wide 変換経由
- **ユーザーブロック配布仕様**: `<exe>/user_blocks/` 配下（サブフォルダ再帰）の `*.vblock.json` と外部 3D モデルを `UserBlockScanner` がスタンプ/定義キャッシュ付きで自動スキャン（保存時は単一ファイル差分更新）。マップ JSON には絶対パスを書かずポータブル ID（`user_voxel:...` / `user_model:...`）で参照
- **vcpkg**: `vcpkg.json`（SDL3, GLM, ImGui `sdl3-binding`/`sdlgpu3-binding`, nlohmann/json, Assimp）はマニフェストモード（`x64-windows`）で `vcpkg_installed/` へ自動展開、依存 DLL を `x64/Debug/`・`x64/Release/` へ自動配置
- **インクルードパス**: `src/` のみ登録（ファイル名単体 `#include` はビルドエラー）
- **編集履歴原則**: `VoxelMap` 変更は `VoxelBatchCommand` + `VoxelHistory::Execute()`（エディタ内では `CommitMapMutations` / `CommitStateChange`）経由必須
- **大量ブロック描画・ライティング・レイキャスト最適化**: `VoxelMap` の 16×16×16 ビットセット空間索引・`unordered_set` dirty 追跡・一括ロード (`LoadBlockBulk`) を用い、`VoxelChunkMeshBuilder` / `VoxelChunkRenderCache` で 18³ パディング配列による O(1) 6面カリング・`ResolveBlockVisualRef` ゼロコピー参照・向き矢印統合済みの `GpuMeshBuffer` 常駐バッファを構築（枠線テクスチャで追加ドローコール 0、チャンク単位フラスタムカリング、`VoxelRaycast.cpp` で 3D DDA 化）。ライティングは `VoxelLightGrid`（固定 3D 配列＋世代番号 Dijkstra・距離先行 LOS・光源なし時再構築スキップ）＋`VoxelLightRooms`（閉空間 BFS 分離）＋`VoxelLightBaker::BakeSolidCubeFace` 高速パスで処理。自作ブロック (`UserVoxel`) は `VoxelBlockMeshBuilder` で 2D Greedy Meshing＋外周 6 面不透明マスク／7 パート分割し、24 姿勢 LUT (`VoxelOrientation`) 対応のブロック間面カリングと 1024 頂点以下のチャンク統合／共有 GPU バッファ描画を適用。動的プレビュー/ギズモは `DynamicMeshBatch` の再利用バッファで毎フレーム確保を回避

## 拡張ポイント

- `IVoxelCommand` 派生による専用コマンド追加（置換・一括塗装など）
- `VoxelOperations` への新 `VoxelFillShape` 追加（斜面・階段・円柱・球体）
- `VoxelChunkMeshBuilder` 内の同色平面 Greedy Meshing 化・大規模編集時のチャンク再構築タイムスライス化
