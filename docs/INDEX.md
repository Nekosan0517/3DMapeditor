# 3DMapeditor マスター索引 (`docs/INDEX.md`)

> **最優先で読むファイル**: コードベースを探索する前に、まずこの索引から対象モジュールとファイルを特定してください。
> 各ファイルのクラス・関数・行番号は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md)（自動生成）を参照し、必要な行範囲だけ読んでください。

---

## 1. 目的別・逆引きガイド（どのファイルを読むべきか）

### 3D ボクセルエディタ (`src/core3d/`)
| やりたいこと / 調査対象 | まず読むファイル | 関連ファイル |
|---|---|---|
| 3Dエディタ本体（フレーム更新・ホバー/レイキャスト・3Dシーン描画統括） | `src/core3d/VoxelEditor3D.h` / `.cpp` | `VoxelEditorUI.h`, `VoxelRenderer3D.h`, `Camera3D.h` |
| 3Dエディタ入力処理（キーボードショートカット・マウス/ツール操作・移動ドラッグ） | `src/core3d/VoxelEditorInput.cpp` | `src/core3d/VoxelEditor3D.h` |
| 3Dエディタ基本編集（配置・削除・回転・移動・選択・カメラフォーカス・Undo/Redo） | `src/core3d/VoxelEditorActions.cpp` | `src/core3d/VoxelEditor3D.h`, `VoxelHistory.h`, `VoxelSelection.h` |
| 3Dエディタ一括操作（コピペ・埋尽・デモ生成・全消去・JSON入出力・モデル登録） | `src/core3d/VoxelEditorBulkOps.cpp` | `src/core3d/VoxelEditor3D.h`, `VoxelOperations.h`, `MapJsonSerializer.h` |
| 3Dエディタの ImGui ツールパネル & HUD オーバーレイ | `src/core3d/VoxelEditorUI.h` / `.cpp` | `src/core3d/VoxelEditor3D.h` |
| 3D複数ブロック選択・3D範囲ボックス (`VoxelBounds`, `VoxelSelection`) | `src/core3d/VoxelSelection.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| 3D Undo / Redo コマンド履歴 (`IVoxelCommand`, `VoxelBatchCommand`, `VoxelHistory`) | `src/core3d/VoxelHistory.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| 3Dクリップボード（コピー/回転/貼付）・平面/立方埋め尽くし (`VoxelFillShape`, `VoxelClipboard`) | `src/core3d/VoxelOperations.h` / `.cpp` | `src/core3d/VoxelSelection.h` |
| 3Dボクセル描画・グリッド・向き矢印・選択枠・ゴーストプレビュー | `src/core3d/VoxelRenderer3D.h` / `.cpp` | `VoxelSelection.h`, `BlockRegistry.h`, `ModelCache.h` |
| 3Dオービットカメラ・スクリーン→レイ変換・レイキャスト | `src/core3d/Camera3D.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| 3Dブロック種別カタログ・色・デフォルトモデル定義 | `src/core3d/BlockRegistry.h` / `.cpp` | `src/core3d/VoxelTypes.h` |
| 3Dボクセル座標・向き(`BlockFacing`)・90度回転・ワールド変換行列 | `src/core3d/VoxelTypes.h` | `src/core3d/VoxelMap.h` |
| 3Dボクセルマップデータ管理・チャンクdirty管理 | `src/core3d/VoxelMap.h` / `.cpp` | `src/core3d/VoxelTypes.h` |
| 3Dモデル読込（Assimp → DxLibメッシュ）とキャッシュ | `src/core3d/ModelLoader.h` / `.cpp`, `src/core3d/ModelCache.h` / `.cpp` | `src/core3d/VoxelRenderer3D.cpp` |
| 3Dマップ JSON シリアライズ（保存/読込） | `src/core3d/MapJsonSerializer.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| Dear ImGui (DX11 + Win32) 初期化・フレーム管理 | `src/core3d/ImGuiManager.h` / `.cpp` | `src/app/Win.cpp` |

### アプリ基盤 (`src/app/`) & ビルド
| やりたいこと / 調査対象 | まず読むファイル | 関連ファイル |
|---|---|---|
| アプリ起動・メインループ・DxLib/ImGui 初期化 | `src/app/Win.cpp` | `src/app/Config.h`, `src/core3d/VoxelEditor3D.h` |
| ウィンドウサイズ等の定数設定 | `src/app/Config.h` | `src/app/Win.cpp` |
| Win32 ファイル選択ダイアログ・拡張子フィルタ | `src/app/FileDialog.h` / `.cpp` | `src/app/Win.cpp` |
| ビルド設定・依存ライブラリ | `CMakeLists.txt`, `CMakePresets.json`, `vcpkg.json` | `docs/ARCHITECTURE.md` |

---

## 2. ディレクトリ構成

| パス | 役割 | エージェントの扱い |
|---|---|---|
| `src/core3d/` | 3Dボクセルエディタ本体、選択・履歴・コピペ・埋尽・描画・カメラ・モデル読込・JSON・ImGui | 読む |
| `src/app/` | エントリーポイント (`WinMain`)、設定、Win32ファイルダイアログ | 読む |
| `docs/` | この索引・シンボル索引（自動生成）・設計概要 | 読む |
| `scripts/` | `verify.ps1`（ビルド+索引検証）、`git.ps1`（Gitラッパー）、`generate_index.ps1`（索引生成/検証）、`restore_dxlib.ps1`（DxLib復元） | 必要時のみ |
| `packages/` | DxLib NuGet パッケージ（git 管理外・編集禁止） | 読まない |
| `build/` | CMake 出力 + `build/vcpkg_installed/`（vcpkg 依存） | 読まない |

---

## 3. ドキュメント一覧

- [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) — **自動生成**のファイル×シンボル×行番号マップ
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — モジュール依存関係、アーキテクチャ、メインループ、コーディング規約
- [`../README.md`](../README.md) — セットアップ・ビルド・実行手順
