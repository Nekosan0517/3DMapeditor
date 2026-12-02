# 3DMapeditor マスター索引

> 探索起点。シンボル・行番号は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) / [`docs/index/`](index/) 参照。

## 目的別逆引き

### `src/core3d/`
| 対象 | 主ファイル | 関連 |
|---|---|---|
| エディタ本体（更新・ホバー・状態管理） | `VoxelEditor3D.h` / `.cpp` | `VoxelEditorRender.cpp`, `Camera3D.h` |
| 描画統括（3Dパス・プレビュー・UI呼出） | `VoxelEditorRender.cpp` | `VoxelRenderer3D.h`, `VoxelGridRenderer.h`, `VoxelEditorUI.h` |
| 入力・ショートカット・ツール操作・移動ドラッグ | `VoxelEditorInput.cpp` | `VoxelEditor3D.h` |
| 基本編集（配置・削除・回転・移動・選択・フォーカス・Undo/Redo） | `VoxelEditorActions.cpp` | `VoxelEditor3D.h`, `VoxelHistory.h`, `VoxelSelection.h` |
| Fill 範囲・形状操作（3ステップFill・クリア） | `VoxelEditorFillOps.cpp` | `VoxelEditor3D.h`, `VoxelOperations.h` |
| 一括操作（コピペ・デモ・全消去・JSON・モデル登録） | `VoxelEditorBulkOps.cpp` | `VoxelEditor3D.h`, `VoxelOperations.h`, `MapJsonSerializer.h` |
| ImGui パネル・HUD オーバーレイ | `VoxelEditorUI.h` / `.cpp` | `VoxelEditor3D.h` |
| 複数選択・3D範囲ボックス (`VoxelBounds`, `VoxelSelection`) | `VoxelSelection.h` / `.cpp` | `VoxelMap.h` |
| Undo/Redo 履歴 (`IVoxelCommand`, `VoxelBatchCommand`, `VoxelHistory`) | `VoxelHistory.h` / `.cpp` | `VoxelMap.h` |
| クリップボード・埋尽 (`VoxelClipboard`, `VoxelFillShape`) | `VoxelOperations.h` / `.cpp` | `VoxelSelection.h` |
| 3D描画（パス・ライト・ブロック・向き矢印・ゴースト） | `VoxelRenderer3D.h` / `.cpp` | `VoxelSelection.h`, `BlockRegistry.h`, `ModelCache.h` |
| 編集グリッド描画（通常XZ・Fill原点XZ・垂直グリッド） | `VoxelGridRenderer.h` / `.cpp` | `VoxelTypes.h` |
| オービットカメラ・レイ変換・レイキャスト | `Camera3D.h` / `.cpp` | `VoxelMap.h` |
| ブロック定義・色・デフォルトモデル | `BlockRegistry.h` / `.cpp` | `VoxelTypes.h` |
| 座標・向き (`BlockFacing`)・90度回転・ワールド行列 | `VoxelTypes.h` | `VoxelMap.h` |
| マップデータ・チャンク dirty 管理 | `VoxelMap.h` / `.cpp` | `VoxelTypes.h` |
| Assimp→DxLib モデル読込・キャッシュ | `ModelLoader.h` / `.cpp`, `ModelCache.h` / `.cpp` | `VoxelRenderer3D.cpp` |
| マップ JSON 入出力 | `MapJsonSerializer.h` / `.cpp` | `VoxelMap.h` |
| ImGui (DX11 + Win32) 初期化・フレーム管理 | `ImGuiManager.h` / `.cpp` | `src/app/Win.cpp` |

### `src/app/`・ビルド
| 対象 | 主ファイル | 関連 |
|---|---|---|
| エントリーポイント・メインループ・DxLib/ImGui 初期化 | `src/app/Win.cpp` | `Config.h`, `VoxelEditor3D.h` |
| ウィンドウ定数 | `src/app/Config.h` | `Win.cpp` |
| Win32 ファイル選択ダイアログ | `src/app/FileDialog.h` / `.cpp` | `Win.cpp` |
| ビルド設定・依存 | `CMakeLists.txt`, `CMakePresets.json`, `vcpkg.json` | `docs/ARCHITECTURE.md` |

## ディレクトリ扱い

| パス | 役割 | 探索 |
|---|---|---|
| `src/core3d/` | 3D ボクセルエディタ本体・編集規約 (`AGENTS.md`) | 可 |
| `src/app/` | `WinMain`・定数・Win32 ダイアログ | 可 |
| `docs/` | 索引・自動生成シンボル索引・設計要点 | 可 |
| `scripts/` | `verify.ps1`, `git.cmd`, `generate_index.ps1`, `restore_dxlib.ps1` | 必要時 |
| `packages/`, `build/`, `.vs/` | DxLib NuGet・CMake/vcpkg 生成物（git 管理外） | 禁止 |
