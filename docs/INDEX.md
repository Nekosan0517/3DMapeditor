# 3DMapeditor マスター索引 (`docs/INDEX.md`)

> **最優先で読むファイル**: コードベースを探索する前に、まずこの索引から対象モジュールとファイルを特定してください。
> 各ファイルのクラス・関数・行番号は [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md)（自動生成）を参照し、必要な行範囲だけ読んでください。

---

## 1. 目的別・逆引きガイド（どのファイルを読むべきか）

| やりたいこと / 調査対象 | まず読むファイル | 関連ファイル |
|---|---|---|
| アプリ起動・メインループ・アセット読込・F5/F9 ショートカット | `src/app/Win.cpp` | `src/app/Config.h` |
| ウィンドウサイズ・グリッドサイズ等の定数設定 | `src/app/Config.h` | `src/app/Win.cpp` |
| 画面左上の操作ヘルプ・ステータスメッセージ (`StatusMessage`) | `src/app/HudOverlay.h` / `.cpp` | `src/app/Win.cpp` |
| ImGui 3D ツールパネル（向き/回転・2D→3D変換・JSON・モデル読込） | `src/app/VoxelToolsPanel.h` / `.cpp` | `src/core3d/*` |
| Win32 ファイル選択ダイアログ・拡張子フィルタ | `src/app/FileDialog.h` / `.cpp` | — |
| キーボード・マウス入力の取得 | `src/app/InputManager.h` / `.cpp` | `src/editor/Edit.cpp` |
| 2Dカメラ移動・ズーム・座標変換 | `src/app/Camera.h` / `.cpp` | `src/render/EditorRenderer.cpp` |
| 編集モード切替・ツール制御・フラグ番号管理・コピー/貼付 | `src/editor/Edit.h` / `.cpp` | `src/editor/EditorState.h` |
| エディタ状態（選択範囲・配置ブロック・レイヤー等） | `src/editor/EditorState.h` / `.cpp` | `src/editor/Edit.cpp` |
| ブロック配置・削除・移動・ドラッグ操作 | `src/editor/BlockActionHandler.h` / `.cpp` | `src/editor/Command.h` |
| Undo / Redo 履歴管理 | `src/editor/HistoryManager.h` / `.cpp` | `src/editor/Command.h` / `.cpp` |
| 2Dマップ描画のエントリ・チャンクキャッシュ・レイヤー描画 | `src/render/EditorRenderer.cpp` | `src/render/EditorRenderer.h` |
| グリッド・カーソル・選択矩形・移動/貼付プレビュー・フラグ番号描画 | `src/render/EditorRendererOverlay.cpp` | `src/render/EditorRenderer.h` |
| ミニマップ生成・描画 | `src/render/EditorRendererMinimap.cpp` | `src/map/Map.h` |
| 画像ロード・テクスチャアトラス生成 | `src/render/ImageManager.h` / `.cpp` | `src/render/TextureAtlas.h` / `.cpp` |
| 画像アセットパス一覧（`assets/Images/`） | `src/render/AssetCatalog.h` / `.cpp` | `src/map/MapLoad.cpp`, `src/map/MapOutput.cpp` |
| 2Dマップデータ構造・チャンクdirty管理 | `src/map/Map.h` / `.cpp` | `src/render/EditorRenderer.cpp` |
| 2Dマップ CSV 読み込み・書き出し | `src/map/MapLoad.h` / `.cpp`, `src/map/MapOutput.h` / `.cpp` | `src/map/Map.h` |
| 3Dボクセル座標・向き(`BlockFacing`)・変換行列 | `src/core3d/VoxelTypes.h` | `src/core3d/VoxelMap.h` |
| 3Dボクセルマップ管理・2Dマップとの同期 | `src/core3d/VoxelMap.h` / `.cpp` | `src/core3d/VoxelTypes.h`, `src/map/Map.h` |
| 3Dモデル読込（Assimp → DxLibメッシュ） | `src/core3d/ModelLoader.h` / `.cpp` | `src/app/VoxelToolsPanel.cpp` |
| 3Dマップ JSON シリアライズ（保存/読込） | `src/core3d/MapJsonSerializer.h` / `.cpp` | `src/core3d/VoxelMap.h` |
| Dear ImGui (DX11 + Win32) 初期化・フレーム管理 | `src/core3d/ImGuiManager.h` / `.cpp` | `src/app/Win.cpp` |
| ビルド設定・依存ライブラリ | `CMakeLists.txt`, `CMakePresets.json`, `vcpkg.json` | `docs/ARCHITECTURE.md` |

---

## 2. ディレクトリ構成

| パス | 役割 | エージェントの扱い |
|---|---|---|
| `src/app/` | エントリーポイント (`WinMain`)、設定、入力、カメラ、HUD、ImGuiパネル、ファイルダイアログ | 読む |
| `src/editor/` | 編集ロジック、状態管理、ブロック操作、Undo/Redo コマンド | 読む |
| `src/render/` | 2Dレンダラ（チャンク／オーバーレイ／ミニマップ）、画像・アトラス・アセット管理 | 読む |
| `src/map/` | 2Dマップデータモデル、CSV 入出力 | 読む |
| `src/core3d/` | 3Dボクセル基盤、Assimpモデル読込、JSON保存/読込、ImGui管理 | 読む |
| `docs/` | この索引・シンボル索引（自動生成）・設計概要 | 読む |
| `scripts/` | `generate_index.ps1`（索引生成/検証）、`restore_dxlib.ps1`（DxLib復元） | 必要時のみ |
| `assets/Images/` | 実行時画像アセット（PNG） | 読まない |
| `data/` | サンプルマップデータ（大容量 CSV） | 読まない |
| `packages/` | DxLib NuGet パッケージ（git 管理外・編集禁止） | 読まない |
| `build/` | CMake 出力 + `build/vcpkg_installed/`（vcpkg 依存） | 読まない |

---

## 3. ドキュメント一覧

- [`SYMBOL_INDEX.md`](SYMBOL_INDEX.md) — **自動生成**のファイル×シンボル×行番号マップ
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — モジュール依存関係、メインループ、コーディング規約
- [`../README.md`](../README.md) — セットアップ・ビルド・実行手順
