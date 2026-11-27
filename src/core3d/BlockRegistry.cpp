#include "core3d/BlockRegistry.h"

namespace Core3D {

BlockRegistry::BlockRegistry() {
    RegisterDefaults();
}

void BlockRegistry::RegisterDefaults() {
    m_orderedList.clear();
    m_indexById.clear();

    // Standard structural blocks
    Register({ "stone",   "Stone",   { 130, 135, 145 }, false, "" });
    Register({ "grass",   "Grass",   {  95, 165,  85 }, false, "" });
    Register({ "wood",    "Wood",    { 165, 120,  75 }, false, "" });

    // Functional blocks supporting facing & 90-degree rotation
    Register({ "stairs",  "Stairs (Oriented)",  { 195, 160,  95 }, true, "" });
    Register({ "switch",  "Switch (Oriented)",  { 220,  95,  85 }, true, "" });
    Register({ "spawner", "Spawner (Oriented)", { 155,  95, 210 }, true, "" });
}

void BlockRegistry::Register(const BlockDefinition& def) {
    auto it = m_indexById.find(def.id);
    if (it != m_indexById.end()) {
        m_orderedList[it->second] = def;
        return;
    }
    m_indexById[def.id] = m_orderedList.size();
    m_orderedList.push_back(def);
}

const BlockDefinition* BlockRegistry::Find(const std::string& id) const {
    auto it = m_indexById.find(id);
    if (it == m_indexById.end()) {
        return nullptr;
    }
    return &m_orderedList[it->second];
}

} // namespace Core3D
