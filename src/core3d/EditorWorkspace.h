#pragma once

#include "core3d/BlockEditorSession.h"
#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/ModelImportSession.h"
#include "core3d/UserBlockManager.h"
#include "core3d/VoxelEditor3D.h"
#include <cstdint>
#include <string>

namespace Core3D {

enum class WorkspaceTab : uint8_t {
    MapEditor = 0,
    BlockEditor = 1
};

// Top-level application workspace separating Map Editor and Block Editor tabs
// while sharing BlockRegistry, ModelCache, and UserBlockManager auto-scanning.
class EditorWorkspace {
public:
    EditorWorkspace();

    void PopulateMapDemoBlocks();
    void Update(bool allowMouseInput, bool allowKeyboardInput);
    void RenderScene();

    void SwitchTab(WorkspaceTab tab);
    void SyncActiveInputAfterModal();
    WorkspaceTab GetActiveTab() const { return m_activeTab; }

    VoxelEditor3D& GetActiveEditor();
    VoxelEditor3D& GetMapEditor() { return m_mapEditor; }
    VoxelEditor3D& GetBlockEditor() { return m_blockEditor; }
    BlockEditorSession& GetBlockSession() { return m_blockSession; }
    const BlockEditorSession& GetBlockSession() const { return m_blockSession; }

    const BlockRegistry& GetRegistry() const { return m_registry; }
    const UserBlockManager& GetUserBlockManager() const { return m_userBlocks; }

    // User blocks folder actions
    void ForceRescanUserBlocks();
    void OpenUserBlocksFolder();

    // Opens a user voxel block in the Block Editor session and activates the Block Editor tab.
    bool OpenUserBlockInEditor(const std::string& blockId);

    // 3D model import / placement adjustment preview session
    bool IsModelImportActive() const { return m_modelImport.IsActive(); }
    ModelImportSession& GetModelImportSession() { return m_modelImport; }
    const ModelImportSession& GetModelImportSession() const { return m_modelImport; }
    bool BeginModelImport(const std::string& filePath);
    bool BeginModelAdjust(const std::string& blockId);
    bool CommitModelImport();
    void CancelModelImport();

private:
    UserBlockScanResult SyncUserBlocksInternal(bool force, bool reloadUnchanged, bool showStatusOnChange);

    BlockRegistry m_registry;
    ModelCache m_modelCache;
    UserBlockManager m_userBlocks;

    VoxelEditor3D m_mapEditor;
    VoxelEditor3D m_blockEditor;
    BlockEditorSession m_blockSession;
    ModelImportSession m_modelImport;
    WorkspaceTab m_activeTab = WorkspaceTab::MapEditor;
};

} // namespace Core3D
