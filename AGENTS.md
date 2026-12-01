# 3DMapeditor Agent Guidelines (`AGENTS.md`)

このリポジトリで作業する際は、トークン消費とコマンド失敗を最小限に抑えるため以下のルールを厳守してください（一部は `.agents/hooks.json` により機械的に強制されます）。

## 1. 探索は索引から始める（盲目スキャン禁止）
1. まず `docs/INDEX.md` で対象モジュールとファイルを特定する。
2. 関数・クラスの行番号は `docs/SYMBOL_INDEX.md` を `Select-String` 等で引き、必要な行範囲 (`StartLine` / `EndLine`) のみ `read_file` する。400行超の `src/` ファイルを丸読みしない。
3. 依存関係・メインループ・設計方針は `docs/ARCHITECTURE.md` を参照する。
4. **スキャン・読み込み禁止対象**: `build/`、`packages/`、`vcpkg_installed/`、`.vs/`。再帰検索 (`Get-ChildItem -Recurse` / `Select-String`) は必ず `src/`、`docs/`、`scripts/` のいずれかに限定する。

## 2. ビルド・索引・Git コマンド（PATH未登録のためラッパー必須）
この環境では `cmake` と `git` が標準 PATH に登録されていません。生の `cmake` / `git` を直接叩かず、必ず以下のスクリプトを使用してください。

- **ビルド＋索引チェック（標準検証）**:
  ```powershell
  .\scripts\verify.ps1
  ```
- **索引を自動更新してビルド＋検証**:
  ```powershell
  .\scripts\verify.ps1 -FixIndex
  ```
- **CMake 再構成込みでビルド（`CMakeLists.txt` 変更時）**:
  ```powershell
  .\scripts\verify.ps1 -Configure -FixIndex
  ```
- **Git 操作**:
  ```powershell
  .\scripts\git.ps1 status -s
  .\scripts\git.ps1 diff src/
  .\scripts\git.ps1 add <files>
  .\scripts\git.ps1 commit -m "feat: ..."
  ```

## 3. コード配置・規約
- 新規ソースは責務に応じて `src/app/` または `src/core3d/` に配置し、`CMakeLists.txt` のソースリストに追加する。
- インクルードは `src/` 相対パスのみ（例: `#include "core3d/VoxelMap.h"`）。
- 文字コード: `src/` は UTF-8（BOMなし）。`scripts/*.ps1` は ASCII のみ、または UTF-8（BOM付き）。
- **単一責務・肥大化防止**: 1ファイル 400〜500 行を目安に、複数責務を持ち始めたらモジュール分割する。デッドコード・一時ファイルは放置せず削除する。

## 4. 作業完了時の必須チェックとコミット
1. `.\scripts\verify.ps1 -FixIndex` が成功すること（`x64-debug` ビルド成功 ＋ `docs/SYMBOL_INDEX.md` 最新）。
2. 新モジュール・新機能を追加した場合は `docs/INDEX.md` の逆引きテーブルも更新する。
3. `.\scripts\git.ps1 status -s` で不要ファイルが混ざっていないことを確認し、意味のある単位でコミットする（`feat:` / `fix:` / `refactor:` / `docs:` / `chore:`）。
