#include "Core/ActionStack.h"

#include <utility>

void ActionStack::execute(std::unique_ptr<EditorAction> action) {
    action->apply();
    undoStack.push_back(std::move(action));
    redoStack.clear();
}

void ActionStack::record(std::unique_ptr<EditorAction> action) {
    undoStack.push_back(std::move(action));
    redoStack.clear();
}

void ActionStack::undo() {
    if (!undoStack.empty()) {
        undoStack.back()->revert();
        redoStack.push_back(std::move(undoStack.back()));
        undoStack.pop_back();
    }
}

void ActionStack::redo() {
    if (!redoStack.empty()) {
        redoStack.back()->apply();
        undoStack.push_back(std::move(redoStack.back()));
        redoStack.pop_back();
    }
}
