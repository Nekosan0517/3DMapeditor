#pragma once

#include "core3d/VoxelBlockAsset.h"
#include "core3d/VoxelTypes.h"
#include <string>

namespace Core3D {

class BlockRegistry;
class ModelCache;
class UserBlockManager;
class VoxelEditor3D;

// Owns Block Editor session metadata, resolution bounds, overwrite confirmation,
// and save/load orchestration between the block editor VoxelMap and UserBlockManager.
class BlockEditorSession {
public:
    static constexpr const char* kPaintVoxelBlockId = "voxel_paint";
    static constexpr ColorRGB kDefaultPaintColor{ 200, 200, 200 };
    static constexpr int kDefaultResolution = 16;

    BlockEditorSession(
        VoxelEditor3D& blockEditor,
        VoxelEditor3D& mapEditor,
        BlockRegistry& registry,
        ModelCache& modelCache,
        UserBlockManager& userBlocks);

    void StartNewBlock(int resolution = kDefaultResolution, BlockFootprint footprint = {});
    void ChangeResolution(int newResolution);
    void ChangeFootprint(BlockFootprint newFootprint);
    bool OpenUserBlock(const std::string& blockId);

    // Validates and saves current block; sets pending overwrite confirmation if colliding with another file.
    bool RequestSave();
    bool ConfirmOverwriteSave();
    void CancelOverwriteSave();
    void ClearPendingOverwrite();

    int GetResolution() const { return m_resolution; }
    BlockFootprint GetFootprint() const { return m_footprint; }
    std::string& BlockName() { return m_blockName; }
    std::string& BlockCategory() { return m_blockCategory; }
    bool& HasOrientation() { return m_hasOrientation; }
    BlockLightSpec& LightSpec() { return m_lightSpec; }
    const BlockLightSpec& GetLightSpec() const { return m_lightSpec; }

    const std::string& GetEditingSourceBlockId() const { return m_editingSourceBlockId; }
    bool IsEditingExistingBlock() const { return !m_editingSourcePathUtf8.empty(); }
    const std::string& BuildPreviewRelativeSavePath() const;

    bool HasPendingOverwriteConfirm() const { return m_pendingOverwriteConfirm; }
    const std::string& GetPendingOverwriteTarget() const { return m_pendingOverwriteTargetUtf8; }

    static int SanitizeResolution(int resolution);
    static std::string FormatResolutionLabel(int resolution);

private:
    bool ExecuteSave();
    VoxelBlockAsset BuildAssetFromEditor() const;
    void ApplyEditBounds();

    VoxelEditor3D& m_blockEditor;
    VoxelEditor3D& m_mapEditor;
    BlockRegistry& m_registry;
    ModelCache& m_modelCache;
    UserBlockManager& m_userBlocks;

    int m_resolution = kDefaultResolution;
    BlockFootprint m_footprint{};
    std::string m_blockName = "新しいブロック";
    std::string m_blockCategory;
    bool m_hasOrientation = true;
    BlockLightSpec m_lightSpec{};
    std::string m_editingSourceBlockId;
    std::string m_editingSourcePathUtf8;

    bool m_pendingOverwriteConfirm = false;
    std::string m_pendingOverwriteTargetUtf8;

    mutable bool m_previewPathValid = false;
    mutable std::string m_cachedPreviewCategory;
    mutable std::string m_cachedPreviewName;
    mutable std::string m_cachedPreviewPath;
};

} // namespace Core3D
