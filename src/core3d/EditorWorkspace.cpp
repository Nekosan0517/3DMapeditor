#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/EditorWorkspace.h"

#include "core3d/BlockEditorUI.h"
#include "core3d/PathUtils.h"
#include "core3d/VoxelEditorUICommon.h"
#include "core3d/VoxelEditorUI.h"

namespace Core3D {

namespace {

constexpr float kWorkspaceTopBarHeight = 38.0f;
constexpr float kWorkspaceContentTopY = kWorkspaceTopBarHeight + 8.0f;

} // namespace

EditorWorkspace::EditorWorkspace()
    : m_mapEditor(m_registry, m_modelCache),
      m_blockEditor(m_registry, m_modelCache) {

    m_blockEditor.SetColorPaintMode(true);
    m_blockEditor.GetRenderOptions().showOrientationIndicators = false;
    StartNewBlock(16);
    SyncUserBlocksInternal(true, false);
}

void EditorWorkspace::PopulateMapDemoBlocks() {
    m_mapEditor.PopulateDemoBlocks(false);
}

void EditorWorkspace::Update(bool allowMouseInput, bool allowKeyboardInput) {
    SyncUserBlocksInternal(false, true);

    const bool modalOpen = m_pendingOverwriteConfirm;
    const bool mouseAllowed = allowMouseInput && !modalOpen;
    const bool keyAllowed = allowKeyboardInput && !modalOpen;

    if (m_activeTab == WorkspaceTab::MapEditor) {
        m_mapEditor.Update(mouseAllowed, keyAllowed);
    }
    else {
        m_blockEditor.Update(mouseAllowed, keyAllowed);
    }
}

void EditorWorkspace::RenderScene(int screenWidth, int screenHeight) {
    if (m_activeTab == WorkspaceTab::MapEditor) {
        m_mapEditor.RenderScene(screenWidth, screenHeight);
    }
    else {
        m_blockEditor.RenderScene(screenWidth, screenHeight);
    }
}

void EditorWorkspace::RenderUI(
    int screenWidth,
    int screenHeight,
    const FileDialogFn& openFileDialog) {

    BlockEditorUI::RenderWorkspaceTabBar(*this, screenWidth, kWorkspaceTopBarHeight);

    if (m_activeTab == WorkspaceTab::MapEditor) {
        MapEditorUICallbacks callbacks;
        callbacks.onEditUserVoxelBlock = [this](const std::string& blockId) {
            OpenUserBlockInEditor(blockId);
        };
        callbacks.onCreateNewUserBlock = [this]() {
            StartNewBlock(m_blockResolution);
            SwitchTab(WorkspaceTab::BlockEditor);
        };
        callbacks.onRescanUserBlocks = [this]() {
            ForceRescanUserBlocks();
        };
        callbacks.onOpenUserBlocksFolder = [this]() {
            OpenUserBlocksFolder();
        };
        callbacks.userVoxelCount = m_userBlocks.GetVoxelBlockCount();
        callbacks.userModelCount = m_userBlocks.GetModelBlockCount();

        VoxelEditorUI::RenderHudOverlay(m_mapEditor, kWorkspaceContentTopY);
        VoxelEditorUI::RenderToolsWindow(
            m_mapEditor,
            screenWidth,
            screenHeight,
            openFileDialog,
            callbacks,
            kWorkspaceContentTopY);
    }
    else {
        VoxelEditorUICommon::RenderHudOverlay(m_blockEditor, kWorkspaceContentTopY, true);
        BlockEditorUI::RenderBlockToolsWindow(
            *this,
            screenWidth,
            screenHeight,
            kWorkspaceContentTopY);
    }
}

void EditorWorkspace::SwitchTab(WorkspaceTab tab) {
    if (m_activeTab == tab) {
        return;
    }
    m_activeTab = tab;
    SyncUserBlocksInternal(true, false);

    if (m_activeTab == WorkspaceTab::MapEditor) {
        m_mapEditor.OnActivated();
    }
    else {
        m_blockEditor.OnActivated();
    }
}

void EditorWorkspace::ForceRescanUserBlocks() {
    const std::string prevSelectedId = m_mapEditor.GetSelectedBlockId();
    const auto scan = m_userBlocks.PollAndSync(m_registry, m_modelCache, true, true);
    m_mapEditor.SyncSelectedBlockById(prevSelectedId);

    const std::string msg = "ユーザーブロック再スキャン完了 (自作: " +
        std::to_string(scan.voxelBlockCount) + " / 外部3D: " +
        std::to_string(scan.modelBlockCount) + ")";
    m_mapEditor.SetStatusMessage(msg);
    m_blockEditor.SetStatusMessage(msg);
}

void EditorWorkspace::OpenUserBlocksFolder() {
    if (!PathUtils::OpenFolderInExplorer(m_userBlocks.GetRootDirectory())) {
        const std::string msg = "フォルダを開けませんでした: " + m_userBlocks.GetRootDirectoryUtf8();
        m_mapEditor.SetStatusMessage(msg);
        m_blockEditor.SetStatusMessage(msg);
    }
}

void EditorWorkspace::SyncUserBlocksInternal(bool force, bool showStatusOnChange) {
    const std::string prevSelectedId = m_mapEditor.GetSelectedBlockId();
    const auto scan = m_userBlocks.PollAndSync(m_registry, m_modelCache, force);
    if (scan.changed) {
        m_mapEditor.SyncSelectedBlockById(prevSelectedId);
        if (showStatusOnChange) {
            m_mapEditor.SetStatusMessage("ユーザーブロック自動更新 (自作: " +
                std::to_string(scan.voxelBlockCount) + " / 外部3D: " +
                std::to_string(scan.modelBlockCount) + ")");
        }
    }
}

} // namespace Core3D
