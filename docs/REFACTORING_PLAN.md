# 3DMapeditor リファクタリング計画・完了記録

> 状態: **全 Phase (0〜6) および事後デバッグ修正完了**（全 101 ファイル `<= 250行`・警告 0・Debug/Release リビルド検証済）。

## 1. 方針・達成基準

- **原則**: 挙動不変（検出バグのみ明示修正）、1ファイル1責務・目安 250行 / 厳格上限 400行
- **ゲート**: `.\scripts\verify.ps1 -FixIndex` および `.\scripts\verify.ps1 -Configuration Release -Rebuild -FixIndex` 通過、`Mapeditor.vcxproj` / `.filters` / `docs/INDEX.md` / `docs/ARCHITECTURE.md` / `src/core3d/AGENTS.md` 同期

## 2. 肥大化ホットスポット解消結果（当初 250行超 15ファイル）

| 対象ファイル (`src/core3d/`) | 改修前 | 改修後 | 主な分離先・施策 |
|---|---:|---:|---|
| `VoxelEditorRotateOps.cpp` | 375L | 247L | 描画を `VoxelEditorRender` / `ModelRenderer` へ移設、`VoxelBounds::FromBlocks` 置換 |
| `VoxelChunkMeshBuilder.cpp` | 368L | 229L | `VoxelFaceTable` / `BlockVisualResolver` / `GpuMeshBuffer` 共通化 |
| `VoxelEditor3D.h` | 343L | 243L | `VoxelEditorTypes.h`・`EditorInputState`・内部メソッド private 化 |
| `VoxelTypes.h` | 335L | 214L | DxLib 非依存化、`VoxelBounds`・`VoxelTransform`・`VoxelOrientation` へ分離 |
| `VoxelEditorUICommon.cpp` | 334L | 廃止 | `ImGuiWidgets` (214L) / `EditorPanelSections` (195L) / `EditorHudOverlay` (60L) に 3分割 |
| `UserBlockManager.cpp` | 329L | 194L | `UserBlockScanner` (248L) 分離・単一パス差分更新化、`GetExistingCategories` 移設 |
| `VoxelPreviewRenderer.cpp` | 324L | 209L | `VoxelFaceTable`・`DxRenderUtil::DynamicMeshBatch`・`BlockVisualResolver` 共通化 |
| `VoxelEditorActions.cpp` | 319L | 250L | `CommitMapMutations` 導入、Undo/Redo を `VoxelEditorState.cpp` へ集約 |
| `VoxelBlockMeshBuilder.cpp` | 309L | 217L | `BuildSliceMask` / `EmitGreedySliceQuads` 分割、`VoxelFaceTable` 適用 |
| `ModelLoader.cpp` | 307L | 192L | `ModelData.h` / `ModelRenderer` 分離、60,000頂点超メッシュ自動分割 |
| `BlockEditorUI.cpp` | 298L | 219L | タブバーを `WorkspaceUI` へ移設、`EditorWorkspace` 循環依存切断 |
| `VoxelRaycast.cpp` | 279L | 196L | `VoxelRaycast.h` 分離、`InitDdaState` / `StepDda` 抽出 |
| `PathUtils.cpp` | 264L | 163L | ブロック名・フォルダ検証を `BlockNameValidator` へ分離 |
| `VoxelRotateGizmoDraw.cpp` | 257L | 195L | `RingPoint`/定数共有、`DynamicMeshBatch` で毎フレーム vector 確保廃止 |
| `VoxelChunkMeshCache.cpp` | 250L | 162L | `GpuMeshBuffer` 統合、`DrawSubMeshList` 共通化、実描画統計反映 |

## 3. 完了フェーズ一覧

- **[済] Phase 0（デッドコード除去・即時修正）**:
  - 未使用シンボル削除（`VoxelEditor3D::RenderUI`, `SceneObject3D`/`SaveScene3D`/`LoadScene3D`, 履歴バイパス系 `VoxelMap::SetBlockFacing`/`RotateBlockCW`/`CCW`, `DrawSelectedHighlight`, 書込専用フィールド群, 未使用 include/getter 等）
  - C++20 `= default` 比較演算子化（`BlocksEqual` / `OptionalBlocksEqual` / `defsEqual` 削除）
  - `VoxelGridRenderer::DrawBoundedGrid` のライティング状態リーク修正、`m_rotateHoveredOnWasd` 改名、`Win.cpp` 初期化戻り値検証
- **[済] Phase 1（Core Data デカップリング・回転/幾何/IO 統一）**:
  - `VoxelBounds.h/.cpp`・`VoxelTransform.h`・`JsonFileIO.h/.cpp`・`VoxelRaycast.h` 新設、`VoxelTypes.h` の DxLib 依存除去
  - `GetVoxelWorldMatrix` を `OrientationToBasis` ベースへ統合、`VoxelClipboard::RotateY` 等を `VoxelOrientation` 経由へ統一（24姿勢ロール欠落解消）
  - `FileDialog.cpp` UTF-8 変換を `PathUtils` へ統合、対応 3D 拡張子 8種を単一正典化、`VoxelMap::GetAllCoords()` 追加
- **[済] Phase 2（描画基盤共通化・`ModelLoader`/ビルダー分割）**:
  - `VoxelFaceTable.h`・`GpuMeshBuffer.h/.cpp`・`DxRenderUtil.h/.cpp`・`ModelData.h`・`ModelRenderer.h/.cpp`・`BlockVisualResolver.h/.cpp` 新設
  - 6面定義 3重・GPU バッファ RAII 2重・動的ポリゴンバッチ 3重・ブロック視覚解決 3重・向き矢印定数を単一化
  - `VoxelRenderer3D` 静的 GPU リソースの RAII `RenderResources` 化、`VoxelMapRenderOptions` + `VoxelGridOptions` 分離
- **[済] Phase 3（`VoxelEditor3D` 重複圧縮・境界分離・状態分解）**:
  - `EditorInputState.h/.cpp`・`VoxelEditorTypes.h`・`VoxelEditorClipboard.cpp` 新設
  - `CommitMapMutations` で 11箇所のバッチ履歴定型を統合、`RotateBlockAt`/`RotateSelectedBlocks` を状態履歴経由へ統一、`TrimBlocksToEditBounds` の履歴整合担保
  - `ActiveLayerY` / `PlacementFacing` / `PlacementTurn` を不変条件付きセッタ化、内部専用メソッド 15件を private 化
- **[済] Phase 4（`UserBlockManager`・`PathUtils`・`EditorWorkspace` 再編）**:
  - `BlockNameValidator.h/.cpp`・`UserBlockScanner.h/.cpp`・`BlockEditorSession.h/.cpp` 新設（`EditorWorkspaceBlockOps.cpp` 廃止）
  - 単一パス差分スキャン＋`SaveVoxelBlock` 時の単一ファイル差分更新、`BlockRegistry::GetExistingCategories()` 移設、解像度クランプを `4..64` に統一
- **[済] Phase 5（UI 層・App 層分割と循環依存解消）**:
  - `WorkspaceUI.h/.cpp` 新設で `EditorWorkspace`↔`BlockEditorUI` 循環依存を切断
  - `ImGuiWidgets` / `EditorPanelSections` / `EditorHudOverlay` に 3分割、`BlockRegistry::GetGeneration()` によるカテゴリ一覧キャッシュ導入
  - `FileDialogKind` enum で Win32 フィルタ形式を `src/app/FileDialog.cpp` へ隔離、`src/app/GpuSelector.h/.cpp` (`ComPtr` RAII) 抽出、`GetWindowsDirectoryW` 基準の日本語フォント探索化
- **[済] Phase 6（ドキュメント・プロジェクト同期）**:
  - `Mapeditor.vcxproj` / `.filters` / `docs/INDEX.md` / `docs/ARCHITECTURE.md` / `src/core3d/AGENTS.md` / `scripts/generate_index.ps1` 同期完了

## 4. 事後デバッグ監査・修正記録

### A. マウス・キーボード・モーダル操作系汚染対策（5件修正済）
1. **ドラッグ中の ImGui 接触フリーズ解消**: `EditorInputState` で左・右・中 3ボタンを対称管理し、`!allowMouseInput` 抑止を新規押下 (`down && !prevDown`) 限定に変更。`CanStartLeftAction()` と `CanContinueLeftDrag()` を分離し、MoveTool / RotateGizmo ドラッグ中に HUD・パネルへ触れても停止せず滑らかに継続
2. **Win32 `FileDialog::Show()` 後の入力リーク遮断**: `VoxelEditor3D::SyncInputAfterModal()` / `EditorWorkspace::SyncActiveInputAfterModal()` を新設し、`Win.cpp` のダイアログコールバック復帰直後に常時同期（ダブルクリック配置・`Esc`/`Enter` 誤爆・ホイール蓄積を完全抑止、キャンセル時は選択/Fill 状態維持）
3. **タブ切替・モーダル閉鎖時の 1フレームカメラリーク解消**: `SyncCurrentInputState()` で実ボタン状態を正確に同期し、`CanUseRightMouse` の継続条件を `allowMouseInput || (prevRight && m_rightDown)` に厳格化＋`Camera3D::ResetInputAnchor()` 追加
4. **カメラ 3操作の独立ゲート化**: `Camera3D::Update(allowOrbit, allowPan, allowWheel)` へ分離し、右ドラッグ中のホイール誤爆・中ドラッグ途切れ/ImGui からのパン誤爆を解消（ホイールは毎フレーム消費して蓄積防止）
5. **状態競合・誤爆防止**: `ToggleRotateGizmo()` で `ResetMoveDragState()` を明示呼出、`VoxelEditorShortcuts` で `Alt` 押下時ショートカット誤爆を遮断、未使用 `SuppressLeftUntilRelease()` 削除

### B. 大規模データ・GPU・JSON 堅牢性対策（9件修正済）
1. **JSON 破損クラッシュ防止・ストリーム書出・色保存**: `MapJsonSerializer` / `VoxelBlockAsset` の抽出処理を `try/catch` + `is_object()` 保護、`JsonFileIO` を `std::setw` ストリーム書出化（巨大 `dump` 文字列確保廃止）、`VoxelMap::Reserve()` 追加、`useCustomColor`/`customColor` 往復保存対応
2. **広域マップでの MoveTool ドラッグ修正**: 原点基準 `RaycastEditPlane` を選択開始座標基準 `RaycastHorizontalPlaneAtOrigin`（最小半径 1024）へ変更
3. **NTFS 大文字小文字差異・強制再スキャン・低負荷走査**: `SaveVoxelBlock` 後に `std::filesystem::canonical` 正規化、`reloadUnchanged` 時に全モデルの `ModelCache` 無効化、`Scan` の相対パス算出を syscall ゼロの `lexically_relative` 化
4. **65,535頂点超外部モデルの安全分割**: `ModelLoader::AppendAssimpMesh` で 60,000頂点単位の複数 `MeshData3D` バッチへ自動分割
5. **自作ブロック回転プレビューの `voxelSize` スケール整合**: `DrawTranslucentModelIfLoaded` に `UserVoxel` スケール行列を適用
6. **`HollowBox`/`WallsOnly`/`FloorAndCeiling` の `O(表面積)` 化**: 全 3D 体積ループを廃止し境界面直接列挙へ変更、`VoxelClipboard::GetVersion()` 追加
7. **60FPS アイドル選択・プレビューキャッシュ最適化**: `VoxelSelection` に遅延キャッシュ `GetSelectedBounds()`・`O(1)` バージョン照合 `PruneMissingBlocks`・`RestoreSnapshot` の `reserve()`・チャンク限定 `GetCoordsInBounds` を実装。`ClearFillRegion` もチャンク限定化、RotateGizmo / Paste プレビューの毎フレーム再計算を `EditorPreviewCache` / ゼロコピー描画化
8. **履歴メモリ上限保護**: `VoxelHistory` に `DEFAULT_MAX_TOTAL_CHANGES = 500000` 上限を導入し大量一括編集時のメモリ肥大を防止
9. **UI コールバック遅延実行**: `DrawCategorizedBlockGroups` で編集ボタン押下 ID をループ後に実行し、レジストリ更新時のダングリング参照を防止

## 5. パフォーマンス最適化・肥大化解消記録（Step 1〜4 完了）

- **Step 1（ライティング・UI・履歴 即効最適化）**:
  - `VoxelLightGrid::PropagateDirectAndIndirect` で距離二乗判定を 3D DDA (`hasLineOfSight`) より先行化
  - `VoxelChunkMeshCache::Sync` で `EmissiveOnly` 時の全マップ再走査を廃止（チャンク単位 `lightSourceCount` 差分管理）、`ambientBrightness` のみ変更時のライト再伝播スキップ（dirty 同時発生時は安全に再構築）
  - `VoxelHistory::CreateFromMutations` に `FindBlock` ポインタ比較＋単一変更高速パス導入
  - `VoxelSelection::GetVersion()` 追加により `VoxelReplaceUI` の個別選択モードでもキャッシュ有効化
  - `ImGuiWidgets::DrawBlockDefinitionRow` の `std::function`/文字列結合廃止（戻り値構造体＋スタック `snprintf`）、`ComputeIndexSignature` 毎フレーム走査廃止、`ImGuiWidgets::ColorEditRgb` 共通化
  - `BlockEditorSession::BuildPreviewRelativeSavePath`・`ModelImportSession`（ファイル名・ローカル行列・変換後 AABB）・`UserBlockManager::IsPollDue` のキャッシュ化
- **Step 2（ライティング・描画パイプライン最適化）**:
  - `VoxelLightGrid::PropagateDirectAndIndirect` の `bestCost` を固定 3D 配列＋世代番号化（光源ごとのハッシュ確保/解放ゼロ）、`VoxelLightRooms.cpp` へ閉空間 BFS 分離、`HasAnyLightSourceInChunks` で光源 0 時の再計算スキップ
  - `BlockVisualResolver::ResolveBlockVisualRef`（ゼロコピー参照返し・`localMatrix` 事前計算）導入、`VoxelLightBaker::BakeSolidCubeFace` ソリッド面高速パス追加
  - `VoxelChunkMeshBuilder` で 18×18×18 パディング配列による O(1) 6面カリング化、`kMaxBakedUserVoxelVertices` を 1024 へ拡張、`VoxelChunkMeshCache` の外部モデル描画を `worldTransformDirty` へ統合＋チャンクノード再利用
  - `VoxelBlockMeshBuilder` の冗長 `occupied` 配列削除
- **Step 3（重複排除・LUT 化）**:
  - `VoxelOrientation` の 24 姿勢・軸回転を静的 LUT で O(1) 化＋`steps == 0` 早期リターン
  - `VoxelEditorBulkOps`（置換スコープ走査 `ForEachBlockInReplaceScope` 統合）、`VoxelEditorMode`（`CollectEditableMutations` 統合・`GetBlockMap()` 直接走査）、`ModelLoader`（頂点追加同時 AABB 更新で二重走査廃止）、`VoxelPreviewRenderer`（ゴースト描画色キャッシュ）、`ModelImportUI`（静的プリセットラベル）を整理、`BlockEditorUI` の副作用同期を `EditorWorkspace::Update` へ移設
- **Step 4（コアデータ構造・スキャナ最適化）**:
  - `VoxelMap`: `m_dirtyChunks` を `unordered_set` 化、`SetBlock(VoxelBlock&&)` ムーブ版＋同一値早期リターン、`LoadBlockBulk`/`FinishBulkLoad` 追加（`MapJsonSerializer` 適用）
  - `BlockRegistry::SyncUserBlocks` の一括構築化、`VoxelBlockAssetIO::IsVoxelBlockFile` のワイド文字末尾比較ゼロアロケーション化、`UserBlockScanner::Scan` の世代番号 in-place 更新化、`VoxelClipboard::CopyFrom` 二重バージョン加算修正
- **今後の長期アーキテクチャ検討課題**:
  - `VoxelBlock` の `blockId` 整数 ID (`BlockTypeId`) 化＋疎属性 (`modelPath`/`metadata`) サイドテーブル分離によるメモリ圧縮
  - `VoxelMap` のチャンク内フラット配列統合、`UserBlockScanner` のバックグラウンド非同期化、`ModelData3D` の `meshes`/`fullMeshes` 単一 VB 統合
