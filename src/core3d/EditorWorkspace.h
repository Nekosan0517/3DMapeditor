#pragma once

#include "core3d/BlockRegistry.h"
#include "core3d/ModelCache.h"
#include "core3d/UserBlockManager.h"
#include "core3d/VoxelEditor3D.h"
#include <cstdint>
#include <string>
#include <vector>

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
    void RenderScene(int screenWidth, int screenHeight);
    void RenderUI(
        int screenWidth,
        int screenHeight,
        const FileDialogFn& openFileDialog);

    void SwitchTab(WorkspaceTab tab);
    WorkspaceTab GetActiveTab() const { return m_activeTab; }

    VoxelEditor3D& GetMapEditor() { return m_mapEditor; }
    const VoxelEditor3D& GetMapEditor() const { return m_mapEditor; }
    VoxelEditor3D& GetBlockEditor() { return m_blockEditor; }
    const VoxelEditor3D& GetBlockEditor() const { return m_blockEditor; }

    const BlockRegistry& GetRegistry() const { return m_registry; }
    const UserBlockManager& GetUserBlockManager() const { return m_userBlocks; }

    // User blocks folder actions
    void ForceRescanUserBlocks();
    void OpenUserBlocksFolder();

    // Block editor session controls
    void StartNewBlock(int resolution = 16);
    void ChangeBlockResolution(int newResolution);
    bool OpenUserBlockInEditor(const std::string& blockId);

    // Validates and saves current block; sets pending overwrite confirmation if colliding with another file.
    bool RequestSaveCurrentBlock();
    bool ConfirmOverwriteSave();
    void CancelOverwriteSave();

    int GetBlockResolution() const { return m_blockResolution; }
    std::string& BlockName() { return m_blockName; }
    const std::string& BlockName() const { return m_blockName; }
    std::string& BlockCategory() { return m_blockCategory; }
    const std::string& BlockCategory() const { return m_blockCategory; }
    bool& BlockHasOrientation() { return m_blockHasOrientation; }
    bool BlockHasOrientation() const { return m_blockHasOrientation; }

    const std::string& GetEditingSourceBlockId() const { return m_editingSourceBlockId; }
    bool IsEditingExistingBlock() const { return !m_editingSourcePathUtf8.empty(); }
    std::string BuildPreviewRelativeSavePath() const;

    bool HasPendingOverwriteConfirm() const { return m_pendingOverwriteConfirm; }
    const std::string& GetPendingOverwriteTarget() const { return m_pendingOverwriteTargetUtf8; }

private:
    void SyncUserBlocksInternal(bool force, bool showStatusOnChange);
    bool ExecuteSaveCurrentBlock();
    VoxelBlockAsset BuildAssetFromBlockEditor() const;
    void ApplyBlockEditorResolutionBounds(int resolution);

    BlockRegistry m_registry;
    ModelCache m_modelCache;
    UserBlockManager m_userBlocks;

    VoxelEditor3D m_mapEditor;
    VoxelEditor3D m_blockEditor;
    WorkspaceTab m_activeTab = WorkspaceTab::MapEditor;

    int m_blockResolution = 16;
    std::string m_blockName = "新しいブロック";
    std::string m_blockCategory;
    bool m_blockHasOrientation = true;
    std::string m_editingSourceBlockId;
    std::string m_editingSourcePathUtf8;

    bool m_pendingOverwriteConfirm = false;
    std::string m_pendingOverwriteTargetUtf8;
};

} // namespace Core3D
