#pragma once

#include "core3d/ModelPlacement.h"
#include "core3d/VoxelTypes.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Core3D {

enum class BlockSourceKind : uint8_t {
    Builtin = 0,
    UserVoxel = 1,
    UserModel = 2,
    ExternalModel = 3
};

inline bool IsUserBlockSource(BlockSourceKind kind) noexcept {
    return kind == BlockSourceKind::UserVoxel || kind == BlockSourceKind::UserModel;
}

// Metadata describing a type of voxel block.
struct BlockDefinition {
    std::string id;
    std::string displayName;
    ColorRGB color{ 200, 200, 200 };
    bool hasOrientation = false;
    std::string defaultModelPath;
    BlockSourceKind sourceKind = BlockSourceKind::Builtin;
    std::string category;
    std::string sourceFilePath;
    BlockLightSpec light{};
    bool hasEmissiveCells = false;
    BlockFootprint footprint{};
    ModelPlacementTransform modelTransform{};

    bool operator==(const BlockDefinition&) const = default;
};

// Central catalog of available voxel block types.
class BlockRegistry {
public:
    BlockRegistry();

    void RegisterDefaults();
    void Register(const BlockDefinition& def);

    // Replaces all UserVoxel / UserModel entries while preserving Builtin and ExternalModel entries.
    void SyncUserBlocks(const std::vector<BlockDefinition>& userDefs);

    const BlockDefinition* Find(const std::string& id) const;
    int FindIndex(const std::string& id) const;
    const std::vector<BlockDefinition>& GetAll() const { return m_orderedList; }
    std::vector<std::string> GetExistingCategories() const;
    uint64_t GetVersion() const { return m_version; }
    uint64_t GetGeneration() const { return m_version; }

private:
    void RebuildIndex();

    std::vector<BlockDefinition> m_orderedList;
    std::unordered_map<std::string, size_t> m_indexById;
    uint64_t m_version = 0;
};

} // namespace Core3D
