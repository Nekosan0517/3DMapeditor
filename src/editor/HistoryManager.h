#pragma once
#include <stack>
#include <memory>

// ICommandクラスの完全な定義は不要なため、前方宣言に留める
class ICommand;

/**
 * @brief Undo/Redoのコマンド履歴を管理する静的クラス
 */
class HistoryManager {
private:
    static std::stack<std::unique_ptr<ICommand>> m_undoStack;
    static std::stack<std::unique_ptr<ICommand>> m_redoStack;

public:
    static void Init();
    static void DoCommand(std::unique_ptr<ICommand> command);
    static void Undo();
    static void Redo();
};