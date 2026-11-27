#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Core3D {

struct ColorRGB {
    uint8_t r = 200;
    uint8_t g = 200;
    uint8_t b = 200;
};

// Metadata describing a type of voxel block.
// Designed so block definitions can later be loaded dynamically from JSON.
struct BlockDefinition {
    std::string id;
    std::string displayName;
    ColorRGB color{ 200, 200, 200 };
    bool hasOrientation = false;
    std::string defaultModelPath;
};

// Central catalog of available voxel block types.
class BlockRegistry {
public:
    BlockRegistry();

    void RegisterDefaults();
    void Register(const BlockDefinition& def);

    const BlockDefinition* Find(const std::string& id) const;
    const std::vector<BlockDefinition>& GetAll() const { return m_orderedList; }

private:
    std::vector<BlockDefinition> m_orderedList;
    std::unordered_map<std::string, size_t> m_indexById;
};

} // namespace Core3D
