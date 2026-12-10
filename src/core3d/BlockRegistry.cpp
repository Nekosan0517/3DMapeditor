#include "core3d/BlockRegistry.h"

#include <algorithm>

namespace Core3D {

BlockRegistry::BlockRegistry() {
    RegisterDefaults();
}

void BlockRegistry::RegisterDefaults() {
    m_orderedList.clear();
    m_indexById.clear();

    // Standard structural blocks
    Register({ "stone",   "石",   { 130, 135, 145 }, false, "", BlockSourceKind::Builtin, "", "" });
    Register({ "grass",   "草",   {  95, 165,  85 }, false, "", BlockSourceKind::Builtin, "", "" });
    Register({ "wood",    "木材", { 165, 120,  75 }, false, "", BlockSourceKind::Builtin, "", "" });

    // Functional blocks supporting facing & 90-degree rotation
    Register({ "stairs",  "階段（向き対応）",     { 195, 160,  95 }, true, "", BlockSourceKind::Builtin, "", "" });
    Register({ "switch",  "スイッチ（向き対応）", { 220,  95,  85 }, true, "", BlockSourceKind::Builtin, "", "" });
    Register({ "spawner", "スポナー（向き対応）", { 155,  95, 210 }, true, "", BlockSourceKind::Builtin, "", "" });
}

void BlockRegistry::Register(const BlockDefinition& def) {
    ++m_version;
    auto it = m_indexById.find(def.id);
    if (it != m_indexById.end()) {
        m_orderedList[it->second] = def;
        return;
    }
    m_indexById[def.id] = m_orderedList.size();
    m_orderedList.push_back(def);
}

void BlockRegistry::SyncUserBlocks(const std::vector<BlockDefinition>& userDefs) {
    auto defsEqual = [](const BlockDefinition& a, const BlockDefinition& b) {
        return a.id == b.id &&
               a.displayName == b.displayName &&
               a.color.r == b.color.r && a.color.g == b.color.g && a.color.b == b.color.b &&
               a.hasOrientation == b.hasOrientation &&
               a.defaultModelPath == b.defaultModelPath &&
               a.sourceKind == b.sourceKind &&
               a.category == b.category &&
               a.sourceFilePath == b.sourceFilePath;
    };

    size_t existingUserCount = 0;
    bool identical = true;
    for (const auto& def : m_orderedList) {
        if (def.sourceKind == BlockSourceKind::UserVoxel ||
            def.sourceKind == BlockSourceKind::UserModel) {
            if (existingUserCount >= userDefs.size() || !defsEqual(def, userDefs[existingUserCount])) {
                identical = false;
                break;
            }
            ++existingUserCount;
        }
    }
    if (identical && existingUserCount == userDefs.size()) {
        return;
    }

    ++m_version;
    std::vector<BlockDefinition> preserved;
    preserved.reserve(m_orderedList.size());
    for (const auto& def : m_orderedList) {
        if (def.sourceKind != BlockSourceKind::UserVoxel &&
            def.sourceKind != BlockSourceKind::UserModel) {
            preserved.push_back(def);
        }
    }

    m_orderedList = std::move(preserved);
    RebuildIndex();

    for (const auto& userDef : userDefs) {
        Register(userDef);
    }
}

const BlockDefinition* BlockRegistry::Find(const std::string& id) const {
    auto it = m_indexById.find(id);
    if (it == m_indexById.end()) {
        return nullptr;
    }
    return &m_orderedList[it->second];
}

int BlockRegistry::FindIndex(const std::string& id) const {
    auto it = m_indexById.find(id);
    if (it == m_indexById.end()) {
        return -1;
    }
    return static_cast<int>(it->second);
}

void BlockRegistry::RebuildIndex() {
    m_indexById.clear();
    m_indexById.reserve(m_orderedList.size());
    for (size_t i = 0; i < m_orderedList.size(); ++i) {
        m_indexById[m_orderedList[i].id] = i;
    }
}

} // namespace Core3D
