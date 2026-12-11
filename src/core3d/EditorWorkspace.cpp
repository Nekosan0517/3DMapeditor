#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorWorkspace.h"

#include "core3d/PathUtils.h"

namespace Core3D {

EditorWorkspace::EditorWorkspace()
    : m_mapEditor(m_registry, m_modelCache),
      m_blockEditor(m_registry, m_modelCache),
      m_blockSession(m_blockEditor, m_mapEditor, m_registry, m_modelCache, m_userBlocks) {

    m_blockEditor.SetColorPaintMode(true);
    m_blockEditor.GetMapRenderOptions().showOrientationIndicators = false;
    m_blockSession.StartNewBlock(BlockEditorSession::kDefaultResolution);
    SyncUserBlocksInternal(true, false, false);
}

void EditorWorkspace::PopulateMapDemoBlocks() {
    m_mapEditor.PopulateDemoBlocks(false);
}

VoxelEditor3D& EditorWorkspace::GetActiveEditor() {
    return (m_activeTab == WorkspaceTab::MapEditor) ? m_mapEditor : m_blockEditor;
}

void EditorWorkspace::Update(bool allowMouseInput, bool allowKeyboardInput) {
    if (m_modelImport.IsActive()) {
        m_modelImport.Update(allowMouseInput, allowKeyboardInput);
        if (m_modelImport.ConsumeCancelRequest()) {
            CancelModelImport();
        }
        return;
    }

    SyncUserBlocksInternal(false, false, true);
    m_blockEditor.GetMapRenderOptions().forceAllEmissive = m_blockSession.GetLightSpec().enabled;

    const bool modalOpen = m_blockSession.HasPendingOverwriteConfirm();
    const bool mouseAllowed = allowMouseInput && !modalOpen;
    const bool keyAllowed = allowKeyboardInput && !modalOpen;
    GetActiveEditor().Update(mouseAllowed, keyAllowed);
}

void EditorWorkspace::RenderScene() {
    if (m_modelImport.IsActive()) {
        m_modelImport.RenderScene();
        return;
    }
    GetActiveEditor().RenderScene();
}

void EditorWorkspace::SwitchTab(WorkspaceTab tab) {
    if (m_modelImport.IsActive()) {
        CancelModelImport();
    }
    if (m_activeTab == tab) {
        return;
    }
    m_activeTab = tab;
    SyncUserBlocksInternal(true, false, false);
    GetActiveEditor().OnActivated();
}

void EditorWorkspace::SyncActiveInputAfterModal() {
    if (m_modelImport.IsActive()) {
        m_modelImport.SyncInputAfterModal();
    }
    GetActiveEditor().SyncInputAfterModal();
}

void EditorWorkspace::ForceRescanUserBlocks() {
    SyncUserBlocksInternal(true, true, true);
}

void EditorWorkspace::OpenUserBlocksFolder() {
    if (!PathUtils::OpenFolderInExplorer(m_userBlocks.GetRootDirectory())) {
        const std::string msg = "フォルダを開けませんでした: " + m_userBlocks.GetRootDirectoryUtf8();
        m_mapEditor.SetStatusMessage(msg);
        m_blockEditor.SetStatusMessage(msg);
    }
}

bool EditorWorkspace::OpenUserBlockInEditor(const std::string& blockId) {
    if (!m_blockSession.OpenUserBlock(blockId)) {
        return false;
    }
    SwitchTab(WorkspaceTab::BlockEditor);
    return true;
}

bool EditorWorkspace::BeginModelImport(const std::string& filePath) {
    std::string err;
    if (!m_modelImport.OpenForNewModel(filePath, m_modelCache, &err)) {
        m_mapEditor.SetStatusMessage("モデル読込失敗: " + err);
        return false;
    }
    return true;
}

bool EditorWorkspace::BeginModelAdjust(const std::string& blockId) {
    const BlockDefinition* def = m_registry.Find(blockId);
    if (!def || def->defaultModelPath.empty()) {
        return false;
    }
    std::string err;
    if (!m_modelImport.OpenForExistingBlock(*def, m_modelCache, &err)) {
        m_mapEditor.SetStatusMessage("モデル読込失敗: " + err);
        return false;
    }
    return true;
}

bool EditorWorkspace::CommitModelImport() {
    if (!m_modelImport.IsActive()) {
        return false;
    }

    if (!m_modelImport.IsEditingExistingBlock()) {
        const bool ok = m_mapEditor.RegisterModelBlock(
            m_modelImport.GetModelPath(),
            m_modelImport.GetTransform(),
            m_modelImport.GetDisplayName(),
            m_modelImport.GetFootprint());
        m_modelImport.Close();
        m_mapEditor.SyncInputAfterModal();
        return ok;
    }

    const std::string blockId = m_modelImport.GetEditingBlockId();
    const BlockDefinition* existing = m_registry.Find(blockId);
    if (!existing) {
        m_modelImport.Close();
        m_mapEditor.SyncInputAfterModal();
        return false;
    }

    BlockDefinition updated = *existing;
    updated.modelTransform = ModelPlacement::Sanitize(m_modelImport.GetTransform());
    updated.footprint = m_modelImport.GetFootprint().Sanitized();

    if (updated.sourceKind == BlockSourceKind::UserModel) {
        std::string err;
        const auto modelFsPath = PathUtils::PathFromUtf8(updated.defaultModelPath);
        const bool saved = ModelPlacement::SaveSidecar(
            modelFsPath, updated.modelTransform, updated.footprint, &err);
        m_registry.Register(updated);
        SyncUserBlocksInternal(true, true, false);
        m_mapEditor.SyncSelectedBlockById(blockId);
        m_mapEditor.SetStatusMessage(saved
            ? ("モデル配置設定を保存: " + updated.displayName)
            : ("設定適用（保存失敗: " + err + "）"));
    }
    else {
        m_registry.Register(updated);
        m_mapEditor.SyncSelectedBlockById(blockId);
        m_mapEditor.SetStatusMessage("モデル配置設定を更新: " + updated.displayName);
    }

    m_modelImport.Close();
    m_mapEditor.SyncInputAfterModal();
    return true;
}

void EditorWorkspace::CancelModelImport() {
    if (!m_modelImport.IsActive()) {
        return;
    }
    m_modelImport.Close();
    GetActiveEditor().SyncInputAfterModal();
    m_mapEditor.SetStatusMessage("モデル設定をキャンセルしました");
}

UserBlockScanResult EditorWorkspace::SyncUserBlocksInternal(
    bool force,
    bool reloadUnchanged,
    bool showStatusOnChange) {

    if (!force && !reloadUnchanged && !m_userBlocks.IsPollDue()) {
        UserBlockScanResult cached{};
        cached.voxelBlockCount = m_userBlocks.GetVoxelBlockCount();
        cached.modelBlockCount = m_userBlocks.GetModelBlockCount();
        return cached;
    }

    const std::string prevSelectedId = m_mapEditor.GetSelectedBlockId();
    const auto scan = m_userBlocks.PollAndSync(m_registry, m_modelCache, force, reloadUnchanged);
    if (scan.changed || reloadUnchanged) {
        m_mapEditor.SyncSelectedBlockById(prevSelectedId);
    }
    if (reloadUnchanged || (scan.changed && showStatusOnChange)) {
        const std::string prefix = reloadUnchanged
            ? "ユーザーブロック再スキャン完了"
            : "ユーザーブロック自動更新";
        const std::string msg = prefix + " (自作: " +
            std::to_string(scan.voxelBlockCount) + " / 外部3D: " +
            std::to_string(scan.modelBlockCount) + ")";
        m_mapEditor.SetStatusMessage(msg);
        if (reloadUnchanged) {
            m_blockEditor.SetStatusMessage(msg);
        }
    }
    return scan;
}

} // namespace Core3D
