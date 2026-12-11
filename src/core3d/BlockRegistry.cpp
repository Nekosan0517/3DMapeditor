#include "core3d/BlockRegistry.h"

#include <algorithm>
#include <set>

namespace Core3D {

BlockRegistry::BlockRegistry() {
    RegisterDefaults();
}

void BlockRegistry::RegisterDefaults() {
    m_orderedList.clear();
    m_indexById.clear();
    ++m_version;

    // Standard structural blocks
    Register({ "stone",   "石",   { 130, 135, 145 }, false, "", BlockSourceKind::Builtin, "", "" });
    Register({ "grass",   "草",   {  95, 165,  85 }, false, "", BlockSourceKind::Builtin, "", "" });
    Register({ "wood",    "木材", { 165, 120,  75 }, false, "", BlockSourceKind::Builtin, "", "" });

    // Functional blocks supporting facing & 90-degree rotation
    Register({ "stairs",  "階段（向き対応）",     { 195, 160,  95 }, true, "", BlockSourceKind::Builtin, "", "" });
    Register({ "switch",  "スイッチ（向き対応）", { 220,  95,  85 }, true, "", BlockSourceKind::Builtin, "", "" });
    Register({ "spawner", "スポナー（向き対応）", { 155,  95, 210 }, true, "", BlockSourceKind::Builtin, "", "" });

    // Built-in emissive point light block
    BlockDefinition lightDef{ "light", "光源（ライト）", { 255, 240, 185 }, false, "", BlockSourceKind::Builtin, "", "" };
    lightDef.light = { true, { 255, 235, 185 }, 1.4f, 7.0f };
    Register(lightDef);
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
    size_t existingUserCount = 0;
    bool identical = true;
    for (const auto& def : m_orderedList) {
        if (IsUserBlockSource(def.sourceKind)) {
            if (existingUserCount >= userDefs.size() || def != userDefs[existingUserCount]) {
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
        if (!IsUserBlockSource(def.sourceKind)) {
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

std::vector<std::string> BlockRegistry::GetExistingCategories() const {
    std::set<std::string> unique;
    for (const auto& def : m_orderedList) {
        if (IsUserBlockSource(def.sourceKind) && !def.category.empty()) {
            unique.insert(def.category);
        }
    }
    return std::vector<std::string>(unique.begin(), unique.end());
}

void BlockRegistry::RebuildIndex() {
    m_indexById.clear();
    m_indexById.reserve(m_orderedList.size());
    for (size_t i = 0; i < m_orderedList.size(); ++i) {
        m_indexById[m_orderedList[i].id] = i;
    }
}

} // namespace Core3D
