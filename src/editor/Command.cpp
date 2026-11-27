#include "editor/Command.h"

ActionCommand::ActionCommand(const std::vector<BlockData>& blocksAdded, const std::vector<BlockData>& blocksRemoved)
    : m_blocksAdded(blocksAdded), m_blocksRemoved(blocksRemoved) {
}

void ActionCommand::Execute() {
    for (const auto& block : m_blocksRemoved) Map::RemoveBlock(block.gridX, block.gridY, block.layer);
    for (const auto& block : m_blocksAdded) Map::AddBlock(block.gridX, block.gridY, block.spriteFilename, block.layer);
}

void ActionCommand::Unexecute() {
    for (const auto& block : m_blocksAdded) Map::RemoveBlock(block.gridX, block.gridY, block.layer);
    for (const auto& block : m_blocksRemoved) Map::AddBlock(block.gridX, block.gridY, block.spriteFilename, block.layer);
}