#include "editor/HistoryManager.h"
#include "editor/Command.h" // ICommand, ActionCommand の定義をインクルード

// --- 静的メンバー変数の実体定義 ---
std::stack<std::unique_ptr<ICommand>> HistoryManager::m_undoStack;
std::stack<std::unique_ptr<ICommand>> HistoryManager::m_redoStack;

void HistoryManager::Init() {
    m_undoStack = std::stack<std::unique_ptr<ICommand>>();
    m_redoStack = std::stack<std::unique_ptr<ICommand>>();
}

void HistoryManager::DoCommand(std::unique_ptr<ICommand> command) {
    command->Execute();
    m_undoStack.push(std::move(command));
    m_redoStack = std::stack<std::unique_ptr<ICommand>>();
}

void HistoryManager::Undo() {
    if (m_undoStack.empty()) return;
    auto command = std::move(m_undoStack.top());
    m_undoStack.pop();
    command->Unexecute();
    m_redoStack.push(std::move(command));
}

void HistoryManager::Redo() {
    if (m_redoStack.empty()) return;
    auto command = std::move(m_redoStack.top());
    m_redoStack.pop();
    command->Execute();
    m_undoStack.push(std::move(command));
}