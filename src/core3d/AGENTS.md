# `src/core3d/` 編集規約

- **Undo/Redo 一貫性**: `VoxelMap` を変更する編集操作は必ず `VoxelBatchCommand` 経由で `VoxelHistory::Execute()` を通す（直接変更禁止）
- **画面表示文字列**: DxLib が `_MBCS` 動作のためリテラルは ASCII のみ（日本語表示は `SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)` 導入後）
- **`VoxelEditor3D` 実装配置**:
  - 統括・更新・描画: `VoxelEditor3D.cpp`
  - 入力・ショートカット・ドラッグ: `VoxelEditorInput.cpp`
  - 基本編集・選択・Undo/Redo: `VoxelEditorActions.cpp`
  - コピペ・埋尽・デモ・JSON・モデル登録: `VoxelEditorBulkOps.cpp`
  - ImGui パネル・HUD: `VoxelEditorUI.cpp`
