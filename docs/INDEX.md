# 3DMapeditor マスター索引

> 探索起点。行番号は表の「索引」リンク（[`docs/index/`](index/)）へ直行、全体一覧は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) 参照。

## 目的別逆引き

### `src/core3d/`
| 対象 | 主ファイル | 関連 | 索引 |
|---|---|---|---|
| ワークスペース統括（タブ分離・マップ/ブロック編集統合・自動スキャン連携） | `EditorWorkspace.h` / `.cpp` | `BlockEditorSession.h`, `VoxelEditor3D.h`, `UserBlockManager.h` | [`editor`](index/editor.md) |
| ワークスペース UI 統括（モード切替タブバー・HUD/パネル振分・単一 ImGui ガード） | `WorkspaceUI.h` / `.cpp` | `EditorWorkspace.h`, `VoxelEditorUI.h`, `BlockEditorUI.h`, `EditorHudOverlay.h` | [`editor`](index/editor.md) |
| ブロック編集セッション（解像度境界・メタデータ・保存/上書き確認・読込） | `BlockEditorSession.h` / `.cpp` | `VoxelEditor3D.h`, `UserBlockManager.h`, `BlockNameValidator.h`, `VoxelBounds.h` | [`editor`](index/editor.md) |
| ブロック編集自動実行・操作モニター UI（`--block-script` JSON 段階実行・進捗/RGB/ログ表示） | `BlockEditorAutomation.h` / `.cpp` | `EditorWorkspace.h`, `BlockEditorSession.h`, `Camera3D.h`, `JsonFileIO.h`, `src/app/Win.cpp` | [`editor`](index/editor.md) |
| エディタ本体（更新・ホバー・ツール状態型） | `VoxelEditor3D.h` / `.cpp`, `VoxelEditorTypes.h` | `EditorInputState.h`, `VoxelEditorState.cpp`, `Camera3D.h` | [`editor`](index/editor.md) |
| フレーム入力スナップショット（エッジ検知・UI誤爆抑止・`EditorKey`抽象化） | `EditorInputState.h` / `.cpp`, `EditorKey.h` | `PlatformInput.h`, `VoxelEditor3D.cpp`, `VoxelEditorShortcuts.cpp` | [`editor`](index/editor.md) |
| SDL3 イベント・入力収集（ホイール・フォーカス喪失・リサイズ・スキャンコード） | `PlatformInput.h` / `.cpp` | `EditorInputState.cpp`, `src/app/Win.cpp` | [`rendering_app`](index/rendering_app.md) |
| 状態スナップショット・履歴統合・ツール状態遷移 | `VoxelEditorState.cpp` | `VoxelEditor3D.h`, `VoxelHistory.h`, `VoxelSelection.h` | [`editor`](index/editor.md) |
| 編集モード制約・スポイト・アクティブ化・選択同期 | `VoxelEditorMode.cpp` | `VoxelEditor3D.h`, `VoxelSelection.h` | [`editor`](index/editor.md) |
| 描画統括（3Dパス・グリッド・ツールプレビュー・回転ギズモ重ね描画） | `VoxelEditorRender.cpp` | `VoxelRenderer3D.h`, `VoxelGridRenderer.h`, `ModelRenderer.h` | [`editor`](index/editor.md) |
| キーボードショートカット（ツール・Ctrl操作・回転・削除・スポイト） | `VoxelEditorShortcuts.cpp` | `VoxelEditor3D.h` | [`editor`](index/editor.md) |
| マウス操作・ツールクリック・移動ドラッグ・Altスポイト | `VoxelEditorInput.cpp` | `VoxelEditor3D.h` | [`editor`](index/editor.md) |
| 基本編集（配置・削除・回転・移動・選択・フォーカス・Undo/Redo） | `VoxelEditorActions.cpp` | `VoxelEditor3D.h`, `VoxelHistory.h`, `VoxelSelection.h` | [`editor`](index/editor.md) |
| 回転モード・3軸90°回転ギズモ操作・塊回転確定 | `VoxelEditorRotateOps.cpp` | `VoxelEditor3D.h`, `VoxelRotateGizmo.h`, `VoxelOrientation.h` | [`editor`](index/editor.md) |
| Fill 範囲・形状操作（3ステップFill・クリア） | `VoxelEditorFillOps.cpp` | `VoxelEditor3D.h`, `VoxelOperations.h` | [`editor`](index/editor.md) |
| クリップボード操作（コピー・切取・貼付・クリップボード回転） | `VoxelEditorClipboard.cpp` | `VoxelEditor3D.h`, `VoxelOperations.h` | [`editor`](index/editor.md) |
| シーン入出力・一括操作（デモ・全消去・JSON・モデル登録・ブロック一括置換） | `VoxelEditorBulkOps.cpp` | `VoxelEditor3D.h`, `MapJsonSerializer.h`, `ModelCache.h` | [`editor`](index/editor.md) |
| 汎用 ImGui ウィジェット（右パネル・ハイライトボタン・UTF-8入力・世代キャッシュ付カテゴリ一覧） | `ImGuiWidgets.h` / `.cpp` | `BlockRegistry.h`, `VoxelTypes.h` | [`editor`](index/editor.md) |
| 共通ツールパネルセクション（視点/状態・ツール/履歴・選択/コピペ・一括配置・表示トグル） | `EditorPanelSections.h` / `.cpp` | `VoxelEditor3D.h`, `ImGuiWidgets.h` | [`editor`](index/editor.md) |
| モード非依存 HUD オーバーレイ（操作ヘルプ・FPS/描画統計） | `EditorHudOverlay.h` / `.cpp` | `VoxelEditor3D.h`, `ImGuiWidgets.h` | [`editor`](index/editor.md) |
| マップ編集 ImGui パネル（パレット・向き・保存） | `VoxelEditorUI.h` / `.cpp` | `ImGuiWidgets.h`, `EditorPanelSections.h`, `VoxelReplaceUI.h`, `VoxelEditor3D.h` | [`editor`](index/editor.md) |
| ブロック一括置換 ImGui セクション（範囲自動判定・一致数キャッシュ・置換元/先選択） | `VoxelReplaceUI.h` / `.cpp` | `VoxelEditor3D.h`, `BlockRegistry.h`, `ImGuiWidgets.h` | [`editor`](index/editor.md) |
| ブロック編集 ImGui パネル（登録/保存・カラー・再編集・上書き確認モーダル） | `BlockEditorUI.h` / `.cpp` | `BlockEditorSession.h`, `ImGuiWidgets.h`, `EditorPanelSections.h` | [`editor`](index/editor.md) |
| 3Dモデル読込・マルチブロック配置プレビュー（セッション・3D枠描画・設定 UI） | `ModelImportSession.h` / `.cpp`, `ModelImportPreviewDraw.h` / `.cpp`, `ModelImportUI.h` / `.cpp` | `ModelPlacement.h`, `ModelTransformGizmo.h`, `ModelRenderer.h`, `Camera3D.h`, `EditorWorkspace.h` | [`rendering_app`](index/rendering_app.md) |
| 3Dモデル配置用 無限段階ギズモ（平行移動3軸/3平面・連続回転リング・描画） | `ModelTransformGizmo.h` / `.cpp`, `ModelTransformGizmoRotate.cpp`, `ModelTransformGizmoDraw.cpp` | `ModelPlacement.h`, `Camera3D.h`, `RenderUtil3D.h` | [`rendering_app`](index/rendering_app.md) |
| ImGui (SDL3 + SDL_GPU3) 初期化・イベント・2フェーズ描画・日本語フォント・UIスケール管理 | `ImGuiManager.h` / `.cpp` | `GpuDevice.h`, `UiScaleSettings.h`, `src/app/Win.cpp` | [`editor`](index/editor.md) |
| UI スケール設定モデル・JSON 永続化 (`editor_ui_settings.json`) | `UiScaleSettings.h` / `.cpp` | `JsonFileIO.h`, `PathUtils.h`, `ImGuiManager.h` | [`editor`](index/editor.md) |
| 複数選択・3D範囲ボックス (`VoxelSelection`) | `VoxelSelection.h` / `.cpp` | `VoxelBounds.h`, `VoxelMap.h` | [`voxel_core`](index/voxel_core.md) |
| 整数3D境界ボックス (`VoxelBounds`・GPU非依存) | `VoxelBounds.h` / `.cpp` | `VoxelTypes.h` | [`voxel_core`](index/voxel_core.md) |
| Undo/Redo 履歴 (`IVoxelCommand`, `VoxelBatchCommand`, `VoxelHistory`) | `VoxelHistory.h` / `.cpp` | `VoxelMap.h` | [`voxel_core`](index/voxel_core.md) |
| クリップボード・埋尽 (`VoxelClipboard`, `VoxelFillShape`) | `VoxelOperations.h` / `.cpp` | `VoxelBounds.h`, `VoxelOrientation.h` | [`voxel_core`](index/voxel_core.md) |
| ブロック定義・色・ユーザーブロック同期 (`BlockRegistry`) | `BlockRegistry.h` / `.cpp` | `VoxelTypes.h`, `UserBlockManager.h` | [`voxel_core`](index/voxel_core.md) |
| 共通 JSON ファイル入出力 (`JsonFileIO`) | `JsonFileIO.h` / `.cpp` | `PathUtils.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロック資産 JSON 入出力 (`*.vblock.json`) | `VoxelBlockAsset.h` / `.cpp` | `JsonFileIO.h`, `PathUtils.h`, `VoxelTypes.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロック Greedy メッシュ・外周6面分割生成 (`VoxelBlockMeshBuilder`) | `VoxelBlockMeshBuilder.h` / `.cpp` | `VoxelBlockAsset.h`, `ModelData.h`, `VoxelFaceTable.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロックフォルダ管理・同期オーケストレーション・保存/読込 (`UserBlockManager`) | `UserBlockManager.h` / `.cpp` | `UserBlockScanner.h`, `BlockRegistry.h`, `ModelCache.h`, `BlockNameValidator.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロック再帰走査・スタンプ/定義キャッシュ・差分更新 (`UserBlockScanner`) | `UserBlockScanner.h` / `.cpp` | `BlockRegistry.h`, `VoxelBlockAsset.h`, `PathUtils.h` | [`voxel_core`](index/voxel_core.md) |
| ブロック名・サブフォルダ検証・正規化 (`BlockNameValidator`) | `BlockNameValidator.h` / `.cpp` | `UserBlockManager.cpp`, `BlockEditorSession.cpp` | [`voxel_core`](index/voxel_core.md) |
| UTF-8 パス変換・対応3D拡張子正典・エクスプローラ起動 (`PathUtils`) | `PathUtils.h` / `.cpp` | `UserBlockScanner.cpp`, `FileDialog.cpp`, `JsonFileIO.cpp` | [`voxel_core`](index/voxel_core.md) |
| 座標・色・向き (`BlockFacing`)・純値型ユーティリティ（GPU非依存） | `VoxelTypes.h` | `VoxelMap.h` | [`voxel_core`](index/voxel_core.md) |
| GLM 数学型・左手系/Z=[0,1] 変換・頂点型 (`Vertex3D`/`LineVertex3D`)・フラスタム | `Math3D.h` | `VoxelTransform.h`, `Camera3D.h`, `RenderQueue3D.h` | [`rendering_app`](index/rendering_app.md) |
| ワールド座標変換・AABB・列ベクトルワールド行列 (`VoxelTransform`) | `VoxelTransform.h` | `Math3D.h`, `VoxelTypes.h`, `VoxelBounds.h`, `VoxelOrientation.h` | [`voxel_core`](index/voxel_core.md) |
| 24姿勢直交回転・ワールドXYZ軸90°回転・WASD向き・ピボット塊回転 (`VoxelOrientation`) | `VoxelOrientation.h` / `.cpp` | `VoxelTypes.h`, `VoxelBounds.h`, `VoxelFootprint.h` | [`voxel_core`](index/voxel_core.md) |
| マルチブロック占有幾何・回転後サイズ・面隣接アンカー・2倍区間塊回転 (`VoxelFootprint`) | `VoxelFootprint.h` / `.cpp` | `VoxelTypes.h`, `VoxelBounds.h`, `VoxelOrientation.h` | [`voxel_core`](index/voxel_core.md) |
| マップデータ・チャンク占有ビットセット・マルチブロック空間索引・バッチ衝突検証 (`VoxelMap`) | `VoxelMap.h` / `.cpp`, `VoxelMapMultiBlock.cpp`, `VoxelMapValidation.cpp` | `VoxelTypes.h`, `VoxelBounds.h`, `VoxelFootprint.h` | [`voxel_core`](index/voxel_core.md) |
| マップ JSON 入出力 | `MapJsonSerializer.h` / `.cpp` | `VoxelMap.h`, `JsonFileIO.h` | [`voxel_core`](index/voxel_core.md) |
| SDL3 ウィンドウ・SDL_GPU (D3D12) デバイス・深度ターゲット・バッファ転送 (`GpuDevice`) | `GpuDevice.h` / `.cpp` | `GpuShaders.h`, `GpuMeshBuffer.h`, `src/app/Win.cpp` | [`rendering_app`](index/rendering_app.md) |
| HLSL SM5.1 DXBC コンパイル・パイプラインキャッシュ・枠線/白テクスチャ (`GpuShaders`) | `GpuShaders.h` / `.cpp` | `GpuDevice.h`, `RenderQueue3D.h` | [`rendering_app`](index/rendering_app.md) |
| 2フェーズ3D描画キュー・動的VBO/ラインバッチ・ステート管理 (`RenderQueue3D`) | `RenderQueue3D.h` / `.cpp` | `GpuShaders.h`, `RenderUtil3D.h`, `Camera3D.h` | [`rendering_app`](index/rendering_app.md) |
| 共通描画プリミティブ（6面正典テーブル・GPUバッファRAII・状態ガード・動的バッチ） | `VoxelFaceTable.h`, `GpuMeshBuffer.h` / `.cpp`, `RenderUtil3D.h` / `.cpp` | `RenderQueue3D.h`, `VoxelRenderer3D.h`, `VoxelChunkMeshCache.h` | [`rendering_app`](index/rendering_app.md) |
| ブロック視覚解決・向き矢印寸法定数 (`BlockVisualResolver`) | `BlockVisualResolver.h` / `.cpp` | `BlockRegistry.h`, `ModelCache.h`, `VoxelFaceTable.h` | [`rendering_app`](index/rendering_app.md) |
| 3D描画（パス・RAIIリソース・プレビュー／ゴーストバッチ） | `VoxelRenderer3D.h` / `.cpp`, `VoxelPreviewRenderer.cpp` | `VoxelChunkMeshCache.h`, `RenderQueue3D.h`, `RenderUtil3D.h`, `BlockVisualResolver.h` | [`rendering_app`](index/rendering_app.md) |
| 3軸90°回転ギズモ（2D楕円ドラッグ角・太リボンリング・90°面ノブ描画） | `VoxelRotateGizmo.h` / `.cpp`, `VoxelRotateGizmoDraw.cpp` | `Camera3D.h`, `VoxelOrientation.h`, `RenderUtil3D.h` | [`rendering_app`](index/rendering_app.md) |
| チャンク単位メッシュ構築・面カリング・GPU常駐キャッシュ | `VoxelChunkMeshBuilder.h` / `.cpp`, `VoxelChunkMeshCache.h` / `.cpp` | `VoxelMap.h`, `GpuMeshBuffer.h`, `ModelRenderer.h`, `BlockVisualResolver.h`, `VoxelLightBaker.h` | [`rendering_app`](index/rendering_app.md) |
| 遮蔽付きブロック光グリッド・閉空間間接光・頂点スムーズベイク (`VoxelLightGrid`, `VoxelLightBaker`) | `VoxelLightGrid.h` / `.cpp`, `VoxelLightRooms.cpp`, `VoxelLightBaker.h` / `.cpp` | `VoxelMap.h`, `BlockVisualResolver.h`, `VoxelFaceTable.h`, `VoxelOrientation.h` | [`rendering_app`](index/rendering_app.md) |
| 編集グリッド描画（通常XZ・ブロック編集枠＋正面矢印・Fillグリッド・`VoxelGridOptions`） | `VoxelGridRenderer.h` / `.cpp` | `VoxelTypes.h`, `VoxelBounds.h`, `RenderQueue3D.h`, `RenderUtil3D.h` | [`rendering_app`](index/rendering_app.md) |
| オービットカメラ・GLM投影/レイ変換・フラスタム判定 | `Camera3D.h` / `.cpp` | `Math3D.h`, `EditorInputState.h`, `GpuDevice.h` | [`rendering_app`](index/rendering_app.md) |
| 3D DDA レイキャスト・編集平面交差 (`VoxelRaycast`) | `VoxelRaycast.h` / `.cpp` | `Camera3D.h`, `VoxelMap.h`, `VoxelTransform.h` | [`rendering_app`](index/rendering_app.md) |
| 3Dモデルデータ・Assimp読込・1ブロック配置変換・描画・キャッシュ | `ModelData.h`, `ModelLoader.h` / `.cpp`, `ModelPlacement.h` / `.cpp`, `ModelRenderer.h` / `.cpp`, `ModelCache.h` / `.cpp` | `GpuMeshBuffer.h`, `VoxelBlockMeshBuilder.h`, `RenderUtil3D.h` | [`rendering_app`](index/rendering_app.md) |

### `src/app/`・ビルド
| 対象 | 主ファイル | 関連 | 索引 |
|---|---|---|---|
| エントリーポイント・SDL3 イベントループ・2フェーズ SDL_GPU 描画 | `src/app/Win.cpp` | `Config.h`, `GpuDevice.h`, `GpuShaders.h`, `RenderQueue3D.h`, `WorkspaceUI.h` | [`rendering_app`](index/rendering_app.md) |
| ウィンドウ定数 | `src/app/Config.h` | `Win.cpp` | [`rendering_app`](index/rendering_app.md) |
| Win32 ファイル選択ダイアログ（`FileDialogKind` フィルタ抽象化） | `src/app/FileDialog.h` / `.cpp` | `Win.cpp`, `GpuDevice.h`, `PathUtils.h` | [`rendering_app`](index/rendering_app.md) |
| ビルド設定・依存 | `3DMapeditor.sln`, `Mapeditor.vcxproj`, `Mapeditor.vcxproj.filters`, `vcpkg.json` | `docs/ARCHITECTURE.md` | — |

## ディレクトリ扱い

| パス | 役割 | 探索 |
|---|---|---|
| `src/core3d/` | 3D ボクセルエディタ本体・編集規約 (`AGENTS.md`) | 可 |
| `src/app/` | `WinMain`・定数・Win32 ダイアログ | 可 |
| `docs/` | 索引・自動生成分割シンボル索引・設計要点・リファクタリング計画 (`REFACTORING_PLAN.md`)・操作マニュアル (`manual.html`, `manual_assets/`) | 可 |
| `scripts/` | `verify.ps1`, `git.cmd`, `generate_index.ps1` | 必要時 |
| `.agents/` | PreToolUse トークン効率ガードフック (`hooks.json`, `hooks/guard.js`) | 必要時 |
| `packages/`, `vcpkg_installed/`, `x64/`, `obj/`, `.vs/` | vcpkg・MSBuild 生成物（git 管理外） | 禁止 |
