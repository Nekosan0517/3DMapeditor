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
    SyncUserBlocksInternal(false, false, true);

    const bool modalOpen = m_blockSession.HasPendingOverwriteConfirm();
    const bool mouseAllowed = allowMouseInput && !modalOpen;
    const bool keyAllowed = allowKeyboardInput && !modalOpen;
    GetActiveEditor().Update(mouseAllowed, keyAllowed);
}

void EditorWorkspace::RenderScene() {
    GetActiveEditor().RenderScene();
}

void EditorWorkspace::SwitchTab(WorkspaceTab tab) {
    if (m_activeTab == tab) {
        return;
    }
    m_activeTab = tab;
    SyncUserBlocksInternal(true, false, false);
    GetActiveEditor().OnActivated();
}

void EditorWorkspace::SyncActiveInputAfterModal() {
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

UserBlockScanResult EditorWorkspace::SyncUserBlocksInternal(
    bool force,
    bool reloadUnchanged,
    bool showStatusOnChange) {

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
