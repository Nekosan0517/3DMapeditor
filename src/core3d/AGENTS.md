# `src/core3d/` 編集規約

- **Undo/Redo 一貫性**: `VoxelMap` を変更する編集操作は必ず `VoxelBatchCommand` 経由で `VoxelHistory::Execute()` を通す（直接変更禁止）
- **画面表示文字列**: `Win.cpp` で `SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8)`・`ImGuiManager` で日本語フォント導入済み。UI文字列は UTF-8 日本語可
- **描画責務分離**: パス・マップ・プレビュー描画は `VoxelRenderer3D`、編集グリッド描画は `VoxelGridRenderer`
- **サイズ原則**: 新規・既存問わず 400行厳守（250行超を目安に責務分離）
- **`VoxelEditor3D` / `EditorWorkspace` 実装配置**:
  - ワークスペース統括・タブ切替・自動スキャン連携: `EditorWorkspace.cpp`
  - ブロック編集セッション・保存・上書き確認・読込: `EditorWorkspaceBlockOps.cpp`
  - 統括・更新・状態管理: `VoxelEditor3D.cpp`
  - 編集制約・カラーモード・スポイト・アクティブ化: `VoxelEditorMode.cpp`
  - 描画統括（3Dパス・UI呼出）: `VoxelEditorRender.cpp`
  - キーボードショートカット: `VoxelEditorShortcuts.cpp`
  - マウス操作・ツールクリック・ドラッグ: `VoxelEditorInput.cpp`
  - 基本編集・選択・Undo/Redo: `VoxelEditorActions.cpp`
  - Fill 範囲・形状操作: `VoxelEditorFillOps.cpp`
  - コピペ・デモ・JSON・モデル登録: `VoxelEditorBulkOps.cpp`
  - ImGui 共通コンポーネント: `VoxelEditorUICommon.cpp`
  - マップ編集 ImGui パネル: `VoxelEditorUI.cpp`
  - タブバー・ブロック編集 ImGui パネル: `BlockEditorUI.cpp`
