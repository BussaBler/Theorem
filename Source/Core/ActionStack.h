#pragma once

#include "Core/EditorAction.h"

#include <memory>
#include <vector>

class ActionStack {
  public:
    ActionStack() = default;
    ~ActionStack() = default;

    void execute(std::unique_ptr<EditorAction> action);
    void record(std::unique_ptr<EditorAction> action);
    void undo();
    void redo();

  private:
    std::vector<std::unique_ptr<EditorAction>> undoStack;
    std::vector<std::unique_ptr<EditorAction>> redoStack;
};
