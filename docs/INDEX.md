# 3DMapeditor マスター索引 (`docs/INDEX.md`)

> **最優先で読むファイル**: コードベースを探索する前に、まずこの索引から対象モジュールとファイルを特定してください。
> 各ファイルのクラス・関数・行番号は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md)（自動生成）を参照し、必要な行範囲だけ読んでください。

---

## 1. 目的別・逆引きガイド（どのファイルを読むべきか）

### 3D ボクセルエディタ (`src/core3d/`)
| やりたいこと / 調査対象 | まず読むファイル | 関連ファイル |
|---|---|---|
| 3Dエディタ本体（ツール切替・入力・配置/削除/回転/コピペ/埋尽の統合） | `src/core3d/VoxelEditor3D.h` / `.cpp` | `VoxelEditorUI.h`, `VoxelSelection.h`, `VoxelHistory.h`, `VoxelOperations.h` |
| 3Dエディタの ImGui ツールパネル & HUD オーバーレイ | `src/core3d/VoxelEditorUI.h` / `.cpp` | `src/core3d/VoxelEditor3D.h` |
| 3D複数ブロック選択・3D範囲ボックス (`VoxelBounds`, `VoxelSelection`) | `src/core3d/VoxelSelection.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| 3D Undo / Redo コマンド履歴 (`IVoxelCommand`, `VoxelBatchCommand`, `VoxelHistory`) | `src/core3d/VoxelHistory.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| 3Dクリップボード（コピー/回転/貼付）・平面/立方埋め尽くし (`VoxelFillShape`, `VoxelClipboard`) | `src/core3d/VoxelOperations.h` / `.cpp` | `src/core3d/VoxelSelection.h` |
| 3Dボクセル描画・グリッド・向き矢印・選択枠・ゴーストプレビュー | `src/core3d/VoxelRenderer3D.h` / `.cpp` | `VoxelSelection.h`, `BlockRegistry.h`, `ModelCache.h` |
| 3Dオービットカメラ・スクリーン→レイ変換・レイキャスト | `src/core3d/Camera3D.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| 3Dブロック種別カタログ・色・デフォルトモデル定義 | `src/core3d/BlockRegistry.h` / `.cpp` | `src/core3d/VoxelTypes.h` |
| 3Dボクセル座標・向き(`BlockFacing`)・90度回転・ワールド変換行列 | `src/core3d/VoxelTypes.h` | `src/core3d/VoxelMap.h` |
| 3Dボクセルマップデータ管理・チャンクdirty・2Dマップ取込 | `src/core3d/VoxelMap.h` / `.cpp` | `src/core3d/VoxelTypes.h`, `src/map/Map.h` |
| 3Dモデル読込（Assimp → DxLibメッシュ）とキャッシュ | `src/core3d/ModelLoader.h` / `.cpp`, `src/core3d/ModelCache.h` / `.cpp` | `src/core3d/VoxelRenderer3D.cpp` |
| 3Dマップ JSON シリアライズ（保存/読込） | `src/core3d/MapJsonSerializer.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| Dear ImGui (DX11 + Win32) 初期化・フレーム管理 | `src/core3d/ImGuiManager.h` / `.cpp` | `src/app/Win.cpp` |

### アプリ基盤 (`src/app/`)
| やりたいこと / 調査対象 | まず読むファイル | 関連ファイル |
|---|---|---|
| アプリ起動・メインループ・3D/2Dモード切替・アセット読込 | `src/app/Win.cpp` | `src/app/Config.h`, `src/core3d/VoxelEditor3D.h` |
| ウィンドウサイズ・グリッドサイズ等の定数設定 | `src/app/Config.h` | `src/app/Win.cpp` |
| 2Dモード用 HUD・ステータスメッセージ (`StatusMessage`) | `src/app/HudOverlay.h` / `.cpp` | `src/app/Win.cpp` |
| 2Dモード用 ImGui 3D変換パネル | `src/app/VoxelToolsPanel.h` / `.cpp` | `src/core3d/MapJsonSerializer.h` |
| Win32 ファイル選択ダイアログ・拡張子フィルタ | `src/app/FileDialog.h` / `.cpp` | — |
| 2Dモード用キーボード・マウス入力 | `src/app/InputManager.h` / `.cpp` | `src/editor/Edit.cpp` |
| 2Dカメラ移動・ズーム・座標変換 | `src/app/Camera.h` / `.cpp` | `src/render/EditorRenderer.cpp` |

### レガシー 2D マップエディタ (`src/editor/`, `src/render/`, `src/map/`)
| やりたいこと / 調査対象 | まず読むファイル | 関連ファイル |
|---|---|---|
| 2D編集モード・コピー/カット/貼付・フラグ番号管理 | `src/editor/Edit.h` / `.cpp` | `src/editor/EditorState.h` |
| 2Dエディタ状態（選択範囲・配置ブロック・レイヤー等） | `src/editor/EditorState.h` / `.cpp` | `src/editor/Edit.cpp` |
| 2Dブロック配置・削除・選択・移動操作 | `src/editor/BlockActionHandler.h` / `.cpp` | `src/editor/Command.h` |
| 2D Undo / Redo 履歴管理 | `src/editor/HistoryManager.h` / `.cpp` | `src/editor/Command.h` / `.cpp` |
| 2Dマップ描画（チャンク／オーバーレイ／ミニマップ） | `src/render/EditorRenderer.cpp`, `EditorRendererOverlay.cpp`, `EditorRendererMinimap.cpp` | `src/render/EditorRenderer.h` |
| 画像ロード・テクスチャアトラス・アセットパス一覧 | `src/render/ImageManager.h`, `TextureAtlas.h`, `AssetCatalog.h` | `src/map/MapLoad.cpp` |
| 2Dマップデータ構造・CSV 入出力 | `src/map/Map.h` / `.cpp`, `MapLoad.h` / `.cpp`, `MapOutput.h` / `.cpp` | — |
| ビルド設定・依存ライブラリ | `CMakeLists.txt`, `CMakePresets.json`, `vcpkg.json` | `docs/ARCHITECTURE.md` |

---

## 2. ディレクトリ構成

| パス | 役割 | エージェントの扱い |
|---|---|---|
| `src/core3d/` | 3Dボクセルエディタ本体、選択・履歴・コピペ・埋尽・描画・カメラ・モデル読込・JSON・ImGui | 読む |
| `src/app/` | エントリーポイント (`WinMain`)、設定、入力、2Dカメラ、HUD、ファイルダイアログ | 読む |
| `src/editor/` | レガシー2D編集ロジック、状態管理、ブロック操作、2D Undo/Redo | 必要時のみ |
| `src/render/` | レガシー2Dレンダラ、画像・アトラス・アセット管理 | 必要時のみ |
| `src/map/` | レガシー2Dマップデータモデル、CSV 入出力 | 必要時のみ |
| `docs/` | この索引・シンボル索引（自動生成）・設計概要 | 読む |
| `scripts/` | `generate_index.ps1`（索引生成/検証）、`restore_dxlib.ps1`（DxLib復元） | 必要時のみ |
| `assets/Images/` | 実行時画像アセット（PNG） | 読まない |
| `data/` | サンプルマップデータ（大容量 CSV） | 読まない |
| `packages/` | DxLib NuGet パッケージ（git 管理外・編集禁止） | 読まない |
| `build/` | CMake 出力 + `build/vcpkg_installed/`（vcpkg 依存） | 読まない |

---

## 3. ドキュメント一覧

- [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) — **自動生成**のファイル×シンボル×行番号マップ
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — モジュール依存関係、3D/2Dアーキテクチャ、メインループ、コーディング規約
- [`../README.md`](../README.md) — セットアップ・ビルド・実行手順
