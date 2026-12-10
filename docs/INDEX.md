# 3DMapeditor マスター索引

> 探索起点。行番号は表の「索引」リンク（[`docs/index/`](index/)）へ直行、全体一覧は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) 参照。

## 目的別逆引き

### `src/core3d/`
| 対象 | 主ファイル | 関連 | 索引 |
|---|---|---|---|
| ワークスペース統括（タブ分離・マップ/ブロック編集統合・自動スキャン連携） | `EditorWorkspace.h` / `.cpp`, `EditorWorkspaceBlockOps.cpp` | `VoxelEditor3D.h`, `UserBlockManager.h`, `BlockEditorUI.h` | [`editor`](index/editor.md) |
| エディタ本体（更新・ホバー・入力状態） | `VoxelEditor3D.h` / `.cpp` | `VoxelEditorState.cpp`, `VoxelEditorRender.cpp`, `Camera3D.h` | [`editor`](index/editor.md) |
| 状態スナップショット・履歴統合・ツール状態遷移 | `VoxelEditorState.cpp` | `VoxelEditor3D.h`, `VoxelHistory.h`, `VoxelSelection.h` | [`editor`](index/editor.md) |
| 編集モード制約・スポイト・アクティブ化・選択同期 | `VoxelEditorMode.cpp` | `VoxelEditor3D.h`, `VoxelSelection.h` | [`editor`](index/editor.md) |
| 描画統括（3Dパス・プレビュー・UI呼出） | `VoxelEditorRender.cpp` | `VoxelRenderer3D.h`, `VoxelGridRenderer.h`, `VoxelEditorUI.h` | [`editor`](index/editor.md) |
| キーボードショートカット（ツール・Ctrl操作・回転・削除・スポイト） | `VoxelEditorShortcuts.cpp` | `VoxelEditor3D.h` | [`editor`](index/editor.md) |
| マウス操作・ツールクリック・移動ドラッグ・Altスポイト | `VoxelEditorInput.cpp` | `VoxelEditor3D.h` | [`editor`](index/editor.md) |
| 基本編集（配置・削除・回転・移動・選択・フォーカス・Undo/Redo） | `VoxelEditorActions.cpp` | `VoxelEditor3D.h`, `VoxelHistory.h`, `VoxelSelection.h` | [`editor`](index/editor.md) |
| 回転モード・3軸90°回転ギズモ操作・塊回転確定 | `VoxelEditorRotateOps.cpp` | `VoxelEditor3D.h`, `VoxelRotateGizmo.h`, `VoxelOrientation.h` | [`editor`](index/editor.md) |
| Fill 範囲・形状操作（3ステップFill・クリア） | `VoxelEditorFillOps.cpp` | `VoxelEditor3D.h`, `VoxelOperations.h` | [`editor`](index/editor.md) |
| 一括操作（コピペ・デモ・全消去・JSON・モデル登録） | `VoxelEditorBulkOps.cpp` | `VoxelEditor3D.h`, `VoxelOperations.h`, `MapJsonSerializer.h` | [`editor`](index/editor.md) |
| 共通 ImGui UI コンポーネント（パネル・ツール・選択・Fill・カテゴリ一覧・HUD） | `VoxelEditorUICommon.h` / `.cpp` | `VoxelEditorUI.cpp`, `BlockEditorUI.cpp` | [`editor`](index/editor.md) |
| マップ編集 ImGui パネル（パレット・向き・保存） | `VoxelEditorUI.h` / `.cpp` | `VoxelEditorUICommon.h`, `VoxelEditor3D.h` | [`editor`](index/editor.md) |
| モード切替タブバー・ブロック編集 ImGui パネル・上書き確認 | `BlockEditorUI.h` / `.cpp` | `EditorWorkspace.h`, `VoxelEditorUICommon.h` | [`editor`](index/editor.md) |
| ImGui (DX11 + Win32) 初期化・フレーム管理 | `ImGuiManager.h` / `.cpp` | `src/app/Win.cpp` | [`editor`](index/editor.md) |
| 複数選択・3D範囲ボックス (`VoxelBounds`, `VoxelSelection`) | `VoxelSelection.h` / `.cpp` | `VoxelMap.h` | [`voxel_core`](index/voxel_core.md) |
| Undo/Redo 履歴 (`IVoxelCommand`, `VoxelBatchCommand`, `VoxelHistory`) | `VoxelHistory.h` / `.cpp` | `VoxelMap.h` | [`voxel_core`](index/voxel_core.md) |
| クリップボード・埋尽 (`VoxelClipboard`, `VoxelFillShape`) | `VoxelOperations.h` / `.cpp` | `VoxelSelection.h` | [`voxel_core`](index/voxel_core.md) |
| ブロック定義・色・ユーザーブロック同期 (`BlockRegistry`) | `BlockRegistry.h` / `.cpp` | `VoxelTypes.h`, `UserBlockManager.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロック資産 JSON 入出力 (`*.vblock.json`) | `VoxelBlockAsset.h` / `.cpp` | `PathUtils.h`, `VoxelTypes.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロック Greedy メッシュ・外周6面分割生成 (`VoxelBlockMeshBuilder`) | `VoxelBlockMeshBuilder.h` / `.cpp` | `VoxelBlockAsset.h`, `ModelLoader.h` | [`voxel_core`](index/voxel_core.md) |
| ユーザーブロックフォルダ管理・再帰自動スキャン (`UserBlockManager`) | `UserBlockManager.h` / `.cpp` | `BlockRegistry.h`, `ModelCache.h`, `VoxelBlockAsset.h` | [`voxel_core`](index/voxel_core.md) |
| UTF-8 パス変換・実行ディレクトリ取得・名前検証・エクスプローラ起動 | `PathUtils.h` / `.cpp` | `UserBlockManager.cpp`, `ModelLoader.cpp`, `MapJsonSerializer.cpp` | [`voxel_core`](index/voxel_core.md) |
| 座標・色・向き (`BlockFacing`)・90度回転・ワールド行列 | `VoxelTypes.h` | `VoxelMap.h` | [`voxel_core`](index/voxel_core.md) |
| 24姿勢直交回転・ワールドXYZ軸90°回転・ピボット塊回転 (`VoxelOrientation`) | `VoxelOrientation.h` / `.cpp` | `VoxelTypes.h`, `VoxelSelection.h` | [`voxel_core`](index/voxel_core.md) |
| マップデータ・チャンク dirty 管理 | `VoxelMap.h` / `.cpp` | `VoxelTypes.h` | [`voxel_core`](index/voxel_core.md) |
| マップ JSON 入出力 | `MapJsonSerializer.h` / `.cpp` | `VoxelMap.h`, `PathUtils.h` | [`voxel_core`](index/voxel_core.md) |
| 3D描画（パス・ライト・枠線テクスチャ・プレビュー／ゴーストバッチ） | `VoxelRenderer3D.h` / `.cpp`, `VoxelPreviewRenderer.cpp` | `VoxelChunkMeshCache.h`, `VoxelSelection.h`, `BlockRegistry.h` | [`rendering_app`](index/rendering_app.md) |
| 3軸90°回転ギズモ（2D楕円ドラッグ角・太リボンリング・90°面ノブ描画） | `VoxelRotateGizmo.h` / `.cpp`, `VoxelRotateGizmoDraw.cpp` | `Camera3D.h`, `VoxelOrientation.h` | [`rendering_app`](index/rendering_app.md) |
| チャンク単位メッシュ構築・面カリング・GPU常駐キャッシュ | `VoxelChunkMeshBuilder.h` / `.cpp`, `VoxelChunkMeshCache.h` / `.cpp` | `VoxelMap.h`, `ModelCache.h`, `VoxelRenderer3D.h` | [`rendering_app`](index/rendering_app.md) |
| 編集グリッド描画（通常XZ・ブロック編集枠＋正面矢印・Fillグリッド） | `VoxelGridRenderer.h` / `.cpp` | `VoxelTypes.h`, `VoxelSelection.h` | [`rendering_app`](index/rendering_app.md) |
| オービットカメラ・レイ変換・3D DDA レイキャスト | `Camera3D.h` / `.cpp`, `VoxelRaycast.cpp` | `VoxelMap.h` | [`rendering_app`](index/rendering_app.md) |
| Assimp/ボクセルブロック モデル読込・キャッシュ | `ModelLoader.h` / `.cpp`, `ModelCache.h` / `.cpp` | `VoxelBlockMeshBuilder.h`, `VoxelRenderer3D.cpp` | [`rendering_app`](index/rendering_app.md) |

### `src/app/`・ビルド
| 対象 | 主ファイル | 関連 | 索引 |
|---|---|---|---|
| エントリーポイント・高性能GPU自動選択・メインループ・DxLib/ImGui 初期化 | `src/app/Win.cpp` | `Config.h`, `VoxelEditor3D.h` | [`rendering_app`](index/rendering_app.md) |
| ウィンドウ定数 | `src/app/Config.h` | `Win.cpp` | [`rendering_app`](index/rendering_app.md) |
| Win32 ファイル選択ダイアログ | `src/app/FileDialog.h` / `.cpp` | `Win.cpp` | [`rendering_app`](index/rendering_app.md) |
| ビルド設定・依存 | `3DMapeditor.sln`, `Mapeditor.vcxproj`, `Mapeditor.vcxproj.filters`, `vcpkg.json` | `docs/ARCHITECTURE.md` | — |

## ディレクトリ扱い

| パス | 役割 | 探索 |
|---|---|---|
| `src/core3d/` | 3D ボクセルエディタ本体・編集規約 (`AGENTS.md`) | 可 |
| `src/app/` | `WinMain`・定数・Win32 ダイアログ | 可 |
| `docs/` | 索引・自動生成分割シンボル索引・設計要点・リファクタリング計画 (`REFACTORING_PLAN.md`)・操作マニュアル (`manual.html`, `manual_assets/`) | 可 |
| `scripts/` | `verify.ps1`, `git.cmd`, `generate_index.ps1`, `restore_dxlib.ps1` | 必要時 |
| `.agents/` | PreToolUse トークン効率ガードフック (`hooks.json`, `hooks/guard.js`) | 必要時 |
| `packages/`, `vcpkg_installed/`, `x64/`, `obj/`, `.vs/` | DxLib NuGet・vcpkg・MSBuild 生成物（git 管理外） | 禁止 |
