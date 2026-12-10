# 3DMapeditor リファクタリング計画

> 4領域分割監査（App/UI・`VoxelEditor3D` 10-TU・Core Data/IO・Rendering/Mesh/Gizmo）に基づく段階的計画。

## 1. 方針・ゲート

- **原則**: 挙動不変（既存バグ 2件のみ明示修正）、1ファイル1責務・目安 250行 / 上限 400行
- **実行単位**: 1 Phase = 1 コミット。毎回 `.\scripts\verify.ps1 -FixIndex` 通過＋`Mapeditor.vcxproj` / `.filters` / `docs/INDEX.md` 同期
- **手動スモーク**: マップ編集（配置/削除/選択/移動/3軸回転ギズモ/WASD回転/Fill/コピペ/Undo-Redo/JSON）、ブロック編集（タブ切替/解像度変更/上書き確認保存/既存編集/`user_blocks` 再帰スキャン）、描画（グリッド/矢印/ゴースト/外部モデル/面カリング）

## 2. 肥大化ホットスポット（250行超 15ファイル）

| ファイル (`src/core3d/`) | 現状 | 主因 | 対処 |
|---|---:|---|---|
| `VoxelEditorRotateOps.cpp` | 375L | ギズモ状態・入力・履歴・DxLib 描画混在 | P2, P3 |
| `VoxelChunkMeshBuilder.cpp` | 368L | 6面定義・視覚解決・Solid/UserVoxel・矢印混在 | P2 |
| `VoxelEditor3D.h` | 343L | 76 public / 46+ メンバの God Class | P0, P3 |
| `VoxelTypes.h` | 335L | 純値型・回転・UI文字列・DxLib 行列混在 | P1 |
| `VoxelEditorUICommon.cpp` | 334L | 汎用ウィジェット・共通セクション・HUD 混在 | P5 |
| `UserBlockManager.cpp` | 329L | FS走査・キャッシュ無効化・登録同期・JSON IO 混在 | P4 |
| `VoxelPreviewRenderer.cpp` | 324L | 動的バッチ・6面定義・ゴースト・矢印混在 | P2 |
| `VoxelEditorActions.cpp` | 319L | 履歴バッチ定型反復・複数操作混在 | P3 |
| `VoxelBlockMeshBuilder.cpp` | 309L | 161行の単一 `Build`・6面定義重複 | P2 |
| `ModelLoader.cpp` | 307L | Assimp 読込・GPU RAII・DxLib 描画混在 | P2 |
| `BlockEditorUI.cpp` | 298L | ワークスペースタブバーとブロック編集 UI 混在 | P5 |
| `VoxelRaycast.cpp` | 279L | 119行の `RaycastVoxelMap`・軸分岐重複 | P2 |
| `PathUtils.cpp` | 264L | OS/UTF-8 変換とブロック名検証・Explorer 起動混在 | P4 |
| `VoxelRotateGizmoDraw.cpp` | 257L | リボン計算重複・毎フレーム `vector` 5個確保 | P2 |
| `VoxelChunkMeshCache.cpp` | 250L | `GpuSubMesh` RAII・描画ループ 5系統 inline | P2 |

## 3. 横断課題サマリ

- **責務・依存違反**:
  - `VoxelTypes.h` / `VoxelSelection.h` の DxLib 依存が純データ/IO/履歴 TU へ伝播。`VoxelOrientation.h` / `VoxelOperations.h` が `VoxelBounds` のみのため `VoxelSelection.h`→`VoxelMap.h` へ依存
  - `EditorWorkspace.cpp` ↔ `BlockEditorUI.h` 循環依存＋非 const 参照による直接書換
  - `VoxelEditorRotateOps.cpp` 内の直接 DxLib 描画（`DrawTranslucentModel`, `RenderRotateGizmoOverlay`）
  - `ModelLoader` の4責務混在（Assimp I/O / GPU RAII / ボクセル6面メタ / DxLib 描画）
  - `VoxelRenderer3D.cpp` のファイル静的 GPU ハンドルと `VoxelPreviewRenderer.cpp` の静的バッファ 4個
  - `VoxelEditorUI.cpp` の Win32 `\0` フィルタ文字列直書き、`VoxelEditor3D` の非 const 参照アクセサによる不変条件バイパス
- **主要重複**:
  1. 6面キューブ定義 3重 (`FaceQuadSpec` / `CubeFaceSpec` / `BatchFaceSpec`)
  2. GPU バッファ RAII 2重 (`GpuSubMesh` / `MeshData3D`)
  3. 動的ポリゴンバッチ・`VERTEX3D` 生成 3重 (`FlushDynamicPolygons` / `FlushTris` / `DrawGridPlaneQuad`)
  4. 回転実装 2重 (`VoxelTypes.h` / `VoxelOrientation.cpp` / `VoxelClipboard::RotateY`)
  5. 履歴バッチ定型 11箇所 (`CreateFromMutations` + `CommitStateChange`)
  6. ブロック視覚解決 3重 (`VoxelChunkMeshBuilder` / `VoxelPreviewRenderer` / `VoxelEditorRotateOps`)
  7. AABB 算出 4重 (`VoxelSelection` / `VoxelOperations` / `VoxelEditorRotateOps` / `VoxelMap`)
  8. UTF-8⇔Wide 2重 (`FileDialog.cpp` / `PathUtils.cpp`)、JSON I/O 2重 (`MapJsonSerializer` / `VoxelBlockAsset`)、対応3D拡張子 3重・不一致
  9. ギズモ `RingPoint`/定数、向き矢印寸法、ImGui 右パネル/ハイライトボタン/`ToImVec4`/`user_blocks` 操作 UI
- **既知バグ・不整合**:
  - **[Bug]** `VoxelGridRenderer::DrawBoundedGrid:130` の `SetUseLighting(FALSE)` を `DrawGridPlaneQuad:48` が `TRUE` へ戻し、以降の枠線・矢印にライト状態リーク
  - **[Bug]** `VoxelTypes.h:179-204` (`RotateBlockClockwise/CCW`) が水平面の `quarterTurn` ロールを欠落
  - **[不整合]** `RotateBlockAt` / `RotateSelectedBlocks` が `CommitStateChange` を通さず状態スナップショット復元欠落
  - **[不整合]** 解像度サニタイズ `{8,16,32}` (`EditorWorkspaceBlockOps`) vs `4..64` (`VoxelBlockAsset`)

## 4. 段階的リファクタリング手順

### Phase 0: デッドコード除去・軽微クリーンアップ・即時バグ修正
挙動リスク極小で不要コードと即時バグを先行除去。

- **未使用シンボル削除**:
  - `VoxelEditor3D`: `RenderUI`（`VoxelEditorRender.cpp` の `VoxelEditorUI.h` 逆依存解消）、未使用 getter 5件 (`IsDraggingRotateGizmo`, `IsColorPaintMode`, `GetEditBounds`, `HasFillCornerA`, `HasFillCornerB`)、未使用引数 (`UpdateKeyStates`, `RenderScene`)、未使用 include (`DxLib.h`, `<algorithm>`, `<filesystem>`)
  - `MapJsonSerializer`: `SceneObject3D` / `SaveScene3D` / `LoadScene3D`
  - `VoxelMap`: 履歴バイパスかつ未使用の `SetBlockFacing` / `RotateBlockCW` / `RotateBlockCCW` / `ModifyBlockOrientation`、`HasChunk`
  - `VoxelSelection` / `VoxelHistory` / `UserBlockManager`: `HasCompleteBox` / `GetBoxAnchorB` / `IsSelected`（`GetSelectedCoords` private化）、`VoxelBatchCommand::IsEmpty`、`DoesVoxelBlockExist`
  - `Rendering` 系: `VoxelRenderer3D::DrawSelectedHighlight`（`DrawOrientationIndicator` 内部化）、`ModelLoader::GetSupportedExtensions`、`ModelCache::Size`、`Camera3D::GetDistance/GetYaw/GetPitch`、書込専用フィールド (`GpuSubMesh::vertexCount`, `MeshData3D::name/diffuseTexturePath`, `ModelData3D::sourcePath/totalVertices`, `VoxelRenderStats::rebuiltChunksThisFrame`)、常時 true 引数 `drawInterior`、`GetAxisBasis` 未使用 `outNormal`、`VoxelRotateGizmo.h` 未使用 `Camera3D.h` include
  - `Workspace/App/UI`: `EditorWorkspace.h` 未使用 `<vector>` と未使用 getter 5件、`FileDialog.h` 未使用フィルタ定数、`VoxelEditorUI::RenderHudOverlay` 1行ラッパ
- **C++20 `= default` 化**: `VoxelBlock`, `BlockDefinition`, `ColorRGB`, `VoxelSelectionSnapshot`, `BlockOrientationBasis`, `VoxelFillStateSnapshot`, `VoxelEditorStateSnapshot` → `BlocksEqual`, `OptionalBlocksEqual`, `defsEqual` 削除
- **即時修正**:
  - `VoxelGridRenderer::DrawBoundedGrid` のライティング状態リーク修正
  - `m_rotateHoveredOnR` → `m_rotateHoveredOnWasd` リネーム
  - `VoxelEditorBulkOps`: `RegisterModelBlock` を `SyncSelectedBlockById` 置換、`CutSelection` 二重 `CollectSelectedBlocks` 解消
  - `Win.cpp`: `ImGuiManager::Init()` 戻り値確認、`VoxelRenderer3D.h` 明示 include、コメント修正

### Phase 1: Core Data 層デカップリング・回転/幾何/IO 統一
`VoxelTypes.h` から DxLib を分離し、回転・AABB・JSON/パス処理を単一正典化。

- **`VoxelTypes.h` (335L) 分割**:
  - `VoxelTypes.h`: 純値型・enum・ハッシュ統合（`VoxelCoordHash`/`VoxelChunkCoordHash` 共通化、DxLib 非依存化）
  - `VoxelBounds.h/.cpp` 新設: `VoxelSelection` から分離し `Expand`/`FromCoords`/`FromBlocks` 提供（4箇所の AABB ループ統一、`VoxelOrientation`/`VoxelOperations` の `VoxelSelection` 依存切断）
  - `VoxelTransform.h` 新設: `VoxelToWorldCenter`, `MakeVoxelWorldAABB`, `GetVoxelWorldMatrix`, `BoundsToWorldAABB` を隔離
- **回転統一**:
  - `GetVoxelWorldMatrix` を `OrientationToBasis` ベースへ統合
  - `VoxelClipboard::RotateY`・`StepBlockOrientation`・`RotateBlockClockwise/CCW` を `VoxelOrientation` 経由へ統一（24姿勢ロール欠落解消）、`DegreesToQuarterTurn` と `NormalizeQuarterSteps` 統合
- **IO・補助統一**:
  - `src/app/FileDialog.cpp` の `Utf8ToWide`/`WideToUtf8` 削除 → `PathUtils` 再利用
  - `JsonFileIO.h/.cpp` 新設: `MapJsonSerializer` と `VoxelBlockAsset` の JSON 読込/書込・エラー処理を統合
  - 対応 3D 拡張子リストを 1 箇所へ集約、`IsUserBlockSource(BlockSourceKind)` 追加、`VoxelMap::GetAllCoords()` 追加（全ブロックディープコピー回避）
  - `Camera3D.h` から `VoxelRaycast.h` を分離（`Camera3D.h` の `VoxelMap.h` 依存切断）

### Phase 2: 描画基盤共通化・`ModelLoader` / メッシュビルダー分割
3重のジオメトリ/描画重複を解消し、300L 超の描画・メッシュ TU を 250L 前後へ圧縮。

- **共通描画プリミティブ新設**:
  - `VoxelFaceTable.h`: 6面キューブ定義集約（`FaceQuadSpec`/`CubeFaceSpec`/`BatchFaceSpec` 置換）
  - `GpuMeshBuffer.h/.cpp`: `GpuSubMesh` と `MeshData3D` の GPU バッファ RAII 統合
  - `DxRenderUtil.h/.cpp`: `ScopedRenderState` / `ScopedWorldTransform`、`MakeVertex3D`、再利用バッファ付き `DynamicMeshBatch`（`FlushDynamicPolygons`/`FlushTris`/`DrawGridPlaneQuad` 統一＋毎フレーム確保解消）
- **`ModelLoader` (307L) 分割**:
  - `ModelData.h`（CPU メッシュ＋`GpuMeshBuffer`）、`ModelLoader.h/.cpp`（Assimp I/O 専念＋`ReadAssimpSceneWithFallback`/`ConvertAssimpMesh` 分割）、`ModelRenderer.h/.cpp`（統一 `DrawMesh`＋実統計返却＋`DrawTranslucentModel` 収容）
- **ビルダー・レンダラ整理**:
  - ブロック視覚解決 (`ResolveBlockVisual`/`Color`/`ModelPath`) と向き矢印寸法定数を共有化
  - `VoxelChunkMeshBuilder.cpp` (368L→<240L)、`VoxelBlockMeshBuilder.cpp` (309L→<230L: `BuildSliceMask`/`EmitGreedySliceQuads` 分割)、`VoxelChunkMeshCache.cpp` (250L→<170L: `DrawSubMeshList` 共通化)、`VoxelRaycast.cpp` (279L→<210L: `InitDdaState`/`StepDda` 分割)
  - `VoxelRenderer3D`: 静的 GPU リソース・バッファを RAII `RenderResources` 化、`VoxelRenderOptions` を `VoxelMapRenderOptions` + `VoxelGridOptions` に分離
  - `VoxelRotateGizmo`: `RingPoint`/定数/`ComputeBillboardSide` 共有、`RotateGizmoState` からエディタ固有状態 (`overlayActive`, `isPlacementTarget`, `placementAnchor`) 分離

### Phase 3: `VoxelEditor3D` (10 TU) 重複圧縮・境界分離・状態分解
God Class を整理し、全 TU を 250L 以下へ安定化。

- **履歴・編集操作共通化**:
  - `CommitMapMutations` 導入（11箇所のバッチ履歴定型統一）、`RotateBlockAt`/`RotateSelectedBlocks` を `CommitStateChange` 経由へ統一、`TrimBlocksToEditBounds` の履歴整合担保
  - `ReplaceSelectionInSnapshot` / `CancelRotateGizmoDrag` / `ResetMoveDragState` / `HandleBlockSelectClick` / `VoxelFillStateSnapshot::Reset` 抽出、`CancelTransientToolStates` でプレビューキャッシュ破棄
  - `VoxelEditorShortcuts.cpp`: Paste 回転分岐重複削除＋`HandleCtrlShortcuts`/`HandleEscapeCancel`/`ApplyOrientationStep` 分割
- **描画・入力境界分離**:
  - `VoxelEditorRotateOps.cpp` (375L→<250L): `RenderRotateGizmoOverlay`/`DrawTranslucentModel` 移設＋`ComputeBlocksBounds` を `VoxelBounds::FromBlocks` 置換
  - `VoxelEditorRender.cpp`: `RenderScene` (203L) を `RenderEditGrids`/`RenderToolPreview`/`RenderSelectionBounds` 分割、`DrawSimpleHoverPreview` を `VoxelRenderer3D` 側へ
  - `EditorInputState` 抽出: 3 TU に散在する DxLib 生入力呼び出しと二重 `GetMouseInput` をフレーム先頭1回に集約
- **状態分解・カプセル化**:
  - `VoxelEditor3D.h` (343L→<240L): `FillToolState`/`MoveToolState`/`EditorPreviewCache`/`RotateGizmoOverlayState` に構造体化
  - 非 const 参照アクセサ (`ActiveLayerY`, `PlacementFacing`, `PlacementTurn`) を不変条件付きセッタへ置換、内部専用メソッドを `private` 化
  - `VoxelEditorBulkOps.cpp`: クリップボード操作と JSON/デモ/モデル登録を分離

### Phase 4: `UserBlockManager`・`PathUtils`・`EditorWorkspace` 再編
- **`UserBlockManager.cpp` (329L)**: FS 走査・変更検知 (`UserBlockScanner`) と `ModelCache`/`BlockRegistry` 同期を分離、`PollAndSync` (158L) の二重相対パス計算を 1 パス化、`SaveVoxelBlock` 後の全件再パースを差分更新化、`BuildPreviewRelativeSavePath` 委譲、`GetExistingCategories` を `BlockRegistry` へ移設
- **`PathUtils.cpp` (264L)**: OS/UTF-8 パス変換 (`PathUtils`) とブロック名/サブフォルダ検証 (`BlockNameValidator`) に分離
- **`EditorWorkspace` / `BlockOps` (391L計)**: `BlockEditorSession` 抽出、`GetActiveEditor()`/`ClearPendingOverwrite()`/`SyncUserBlocksInternal` 重複統合、`"voxel_paint"` 定数化、解像度サニタイズ仕様 (`{8,16,32}` vs `4..64`) の明示統一

### Phase 5: UI 層・App 層の分割と循環依存解消
- **循環依存切断**: `WorkspaceUI.h/.cpp` 新設、`RenderWorkspaceTabBar` と `EditorWorkspace::RenderUI` を移設（単方向依存化）
- **`VoxelEditorUICommon.cpp` (334L) 分割**: `ImGuiWidgets`（`DrawRightToolsPanel`/`DrawHighlightButton`/`ToImVec4` 共通化）、`EditorPanelSections`、`EditorHudOverlay`（`HudOverlayConfig` 注入で `isBlockEditorMode` 分岐廃止）
- **`VoxelEditorUI` (242L) & `BlockEditorUI` (298L)**: `DrawPlacementOrientationSection` 抽出、向きコンボを `FacingToDisplayName` 統一、重複 `user_blocks` UI と表示チェックボックス整理、毎フレーム `std::map` 再構築のキャッシュ化
- **App 層境界**: Win32 フィルタ文字列を `FileDialogKind` enum で抽象化、`Win.cpp` から DXGI GPU 選択を `src/app/GpuSelector.h/.cpp` (`ComPtr`/RAII) へ分離、`ImGuiManager` のフォント探索を `GetWindowsDirectoryW` 基準へ改善・`IsInitialized()` ガード集約

### Phase 6: 構成・ドキュメント最終同期
- `Mapeditor.vcxproj` / `.filters` / `docs/INDEX.md` の網羅確認、`docs/ARCHITECTURE.md` の依存図と TU 数表記ずれ（8/9 TU 表記 vs 実態）更新
- `.\scripts\verify.ps1 -Configuration Release -Rebuild -FixIndex` 通過確認
