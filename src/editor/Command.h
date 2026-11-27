#pragma once
#include "map/Map.h"
#include <vector>
#include <memory>

/**
 * @brief コマンドのインターフェース（抽象基底クラス）
 */
class ICommand {
public:
    virtual ~ICommand() = default;
    virtual void Execute() = 0;
    virtual void Unexecute() = 0;
};

/**
 * @brief ブロック（タイル、フラッグ等）の追加・削除操作を記録する具象コマンドクラス
 */
class ActionCommand : public ICommand {
private:
    std::vector<BlockData> m_blocksAdded;
    std::vector<BlockData> m_blocksRemoved;
public:
    ActionCommand(const std::vector<BlockData>& blocksAdded, const std::vector<BlockData>& blocksRemoved);
    void Execute() override;
    void Unexecute() override;
};