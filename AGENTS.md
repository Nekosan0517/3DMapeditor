# 3DMapeditor Agent Rules

## 探索・読み込み
1. 対象ファイル特定: `docs/INDEX.md` → 関数・行番号特定: `docs/index/*.md`（全体一覧は `docs/SYMBOL_INDEX.md`） → `StartLine`/`EndLine` 指定で `read_file`
2. 80行超 `src/` ファイル丸読み禁止（1回上限 150行、シェル経由 `src/` 読込禁止）
3. 読み込み・書込・再帰スキャン禁止: `x64/`, `obj/`, `packages/`, `vcpkg_installed/`, `.vs/`, `.git/`（再帰検索は `src/`, `docs/`, `scripts/` 限定）

## 必須ラッパーコマンド（`msbuild` / `git` は PATH 未登録）
- 検証（MSBuild ビルド＋索引＋行数＋文字コード＋vcxproj 同期＋フック＋MD 容量）: `.\scripts\verify.ps1`
- 索引自動更新込み検証: `.\scripts\verify.ps1 -FixIndex`
- Release / リビルド検証: `.\scripts\verify.ps1 -Configuration Release -Rebuild`（`-Clean` 可）
- Git 操作: `.\scripts\git.cmd <args>`

## 共通制約
- 配置: `src/app/` または `src/core3d/` に配置し、`Mapeditor.vcxproj`（および `Mapeditor.vcxproj.filters`）へ登録
- インクルード: `src/` 相対パスのみ（例: `#include "core3d/VoxelMap.h"`）
- 文字コード: `src/` は UTF-8（BOMなし）、`scripts/*.ps1` は ASCII または UTF-8（BOM付き）
- 肥大化防止: **1ファイル1責務・厳格上限 400行**（250行前後で分割、`verify.ps1` とフックで強制）。デッドコード・一時ファイル即削除
- Markdown 制約: 各 `.md` 上限 **15 KB**（`verify.ps1` で検証）、体言止め・最小記述（ですます禁止・自明事項省略）
- 自動生成索引（`docs/SYMBOL_INDEX.md`, `docs/index/*.md`）の手動編集禁止（`generate_index.ps1` で更新）

## 領域別ルール・詳細参照
- `src/core3d/` 編集規約: `src/core3d/AGENTS.md`
- 設計・独自仕様・ビルド制約: `docs/ARCHITECTURE.md`
- モジュール逆引き: `docs/INDEX.md`

## 完了チェック
1. `.\scripts\verify.ps1 -FixIndex` 成功
2. モジュール追加・変更時は `docs/INDEX.md` 同期
3. `.\scripts\git.cmd status -s` 確認後、`feat:` / `fix:` / `refactor:` / `docs:` / `chore:` で**必ずコミットまで完了**（確認待ち不要）
