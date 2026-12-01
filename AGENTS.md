# 3DMapeditor Agent Rules

## 探索・読み込み
1. 対象ファイル特定: `docs/INDEX.md` → 関数・行番号特定: `docs/SYMBOL_INDEX.md` → 行範囲指定 (`StartLine`/`EndLine`) で `read_file`
2. 400行超 `src/` ファイル丸読み禁止
3. 読み込み・再帰スキャン禁止: `build/`, `packages/`, `vcpkg_installed/`, `.vs/`（再帰検索は `src/`, `docs/`, `scripts/` に限定）

## 必須ラッパーコマンド（`cmake` / `git` は PATH 未登録）
- 検証（ビルド＋索引＋MD容量）: `.\scripts\verify.ps1`
- 索引自動更新込み検証: `.\scripts\verify.ps1 -FixIndex`
- CMake 再構成込み（`CMakeLists.txt` 変更時）: `.\scripts\verify.ps1 -Configure -FixIndex`
- Git 操作: `.\scripts\git.cmd <args>`

## 共通制約
- 配置: `src/app/` または `src/core3d/` に配置し、`CMakeLists.txt` へ登録
- インクルード: `src/` 相対パスのみ（例: `#include "core3d/VoxelMap.h"`）
- 文字コード: `src/` は UTF-8（BOMなし）、`scripts/*.ps1` は ASCII または UTF-8（BOM付き）
- 肥大化防止: 1ファイル 400〜500 行目安で分割、デッドコード・一時ファイル即削除
- Markdown 制約: 各 `.md` 上限 **15 KB**（`verify.ps1` で検証）、体言止め・最小記述（ですます禁止・自明事項省略）

## 領域別ルール・詳細参照
- `src/core3d/` 編集規約: `src/core3d/AGENTS.md`
- 設計・独自仕様・ビルド制約: `docs/ARCHITECTURE.md`
- モジュール逆引き: `docs/INDEX.md`

## 完了チェック
1. `.\scripts\verify.ps1 -FixIndex` 成功
2. モジュール追加・変更時は `docs/INDEX.md` 同期
3. `.\scripts\git.cmd status -s` 確認後、`feat:` / `fix:` / `refactor:` / `docs:` / `chore:` でコミット
