#pragma once

#include "Core/EditorAction.h"
#include "ECS/Components/TransformComponent.h"
#include "ECS/Entity.h"

class TransformAction : public EditorAction {
  public:
    TransformAction(Axiom::Entity entity, Axiom::TransformComponent before, Axiom::TransformComponent after) : entity(entity), before(before), after(after) {}

    void apply() override {
        if (entity) {
            entity.getComponent<Axiom::TransformComponent>() = after;
        }
    }
    void revert() override {
        if (entity) {
            entity.getComponent<Axiom::TransformComponent>() = before;
        }
    }
    std::string name() const override { return "Transform Action"; }

  private:
    Axiom::Entity entity;
    Axiom::TransformComponent before;
    Axiom::TransformComponent after;
};
