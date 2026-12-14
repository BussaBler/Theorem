#pragma once

#include <string>

class EditorAction {
  public:
    virtual ~EditorAction() = default;

    virtual void apply() = 0;
    virtual void revert() = 0;

    virtual std::string name() const = 0;
};
