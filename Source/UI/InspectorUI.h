#pragma once
#include "ECS/Reflection.h"

#include <Axiom.h>
#include <functional>
#include <memory>

class InspectorUI {
  public:
    using OnValueChangedCallback = std::function<void()>;
    using OnRequestAssetCallback = std::function<void(Axiom::UUID*, std::shared_ptr<Axiom::UIButton>, const Axiom::Field&)>;

    static std::shared_ptr<Axiom::UIElement> createFieldUI(Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme* theme, Axiom::Window& window,
                                                           Axiom::AssetManager& assetManager);

  private:
    static void buildFloatUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildIntUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildBoolUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildStringUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildVec2UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildVec3UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildVec4UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
    static void buildColorUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme*);
    static void buildAssetHandleUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme*,
                                   Axiom::Window& window, Axiom::AssetManager& assetManager);
    static void buildEnumUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field);
};
