# Token Efficiency & Navigation Rules

このリポジトリで作業する際は、トークン消費を最小限に抑えるため以下の手順を厳守してください。

## 1. 探索は必ず Markdown 索引から始める
- ソースを読む前に `docs/INDEX.md` で対象モジュールとファイルを特定する。
- クラス・関数の位置は `docs/SYMBOL_INDEX.md` で行番号を確認し、必要な行範囲 (`StartLine` / `EndLine`) のみ `read_file` する。ファイル全体の丸読みは避ける。
- 依存関係・メインループ・規約は `docs/ARCHITECTURE.md` を参照する。

## 2. 検索・スキャン除外対象
以下は巨大または自動生成物のため、明示的な指示がない限り検索・一覧取得の対象にしない（再帰的な `Get-ChildItem` / `grep` は `src/` `docs/` `scripts/` に限定する）：
- `build/`（CMake 出力と `build/vcpkg_installed/` を含む。数 GB）
- `packages/`（DxLib、約 0.9 GB）
- `.vs/`
- `data/`（大容量 CSV）、`assets/`（PNG）

## 3. 索引の鮮度維持
- `src/` 配下でファイルの追加・削除・移動、またはクラス・関数の追加/削除を行ったら、作業完了前に実行する：
  ```powershell
  .\scripts\generate_index.ps1
  ```
  検証だけなら `.\scripts\generate_index.ps1 -Check`（古ければ exit 1）。
- 新モジュール・新機能を追加したら `docs/INDEX.md` の逆引きテーブルも更新する。行数など陳腐化しやすい数値は手書きドキュメントに書かない。

## 4. 新規コードの配置・規約
- 新規ファイルは責務に応じて `src/{app,editor,render,map,core3d}/` に配置し、`CMakeLists.txt` の対応するソースリストに追加する。
- 文字コードは UTF-8（BOMなし）。ただし `scripts/*.ps1` は Windows PowerShell 5.1 対応のため UTF-8（BOM付き）。
- インクルードは `#include "core3d/VoxelMap.h"` のように `src/` 相対パスのみ（ファイル名だけの指定はビルドエラーになる）。
