#pragma once
#include "Core/ActionStack.h"
#include "ECS/Reflection.h"
#include "EditorCamera.h"
#include "Tools/TransformGizmo.h"
#include "UI/AssetBrowser.h"
#include "UI/UIViewport.h"

#include <Axiom.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>

class EditorLayer : public Axiom::Layer {
  public:
    EditorLayer();
    ~EditorLayer() = default;

    void onAttach() override;
    void onDetach() override;
    void onUpdate(float deltaTime) override;
    void onUIRender() override;
    void onEvent(Axiom::Event& event) override;
    void onRender() override;

  private:
    void refreshHierarchyPanel();
    void refreshInspectorPanel();
    void spawnHierarchyContextMenu(Math::Vec2 spawnPos);
    void refreshProfilerPanel();

    void createEmptyEntity();
    void deleteEntity(Axiom::Entity entity);
    void selectEntity(Axiom::Entity entity);
    void updateGizmoHover();

    void buildAssetPickerPopUp(Axiom::Entity entity, std::type_index compTypeIndex, std::shared_ptr<Axiom::UIButton> assetButton, const Axiom::Field& field);

  private:
    Math::uVec2 viewportSize{0, 0};
    std::shared_ptr<Axiom::TextureAsset> textureAsset;
    std::shared_ptr<Axiom::Scene> scene;
    std::unique_ptr<Axiom::Viewport> sceneViewport;
    std::unique_ptr<EditorCamera> editorCamera;
    std::unique_ptr<AssetBrowser> assetBrowser;

    Axiom::UIContext mainUiContext;
    std::shared_ptr<Axiom::UICanvas> uiRoot;
    std::shared_ptr<Axiom::UIViewport> viewportImage;
    std::shared_ptr<Axiom::UIPanel> leftPanel;
    std::shared_ptr<Axiom::UIVerticalBox> hierarchyPanel;
    std::unordered_map<uint32_t, std::shared_ptr<Axiom::UIButton>> hierarchyButtons;
    std::shared_ptr<Axiom::UIVerticalBox> inspectorPanel;
    std::shared_ptr<Axiom::UIVerticalBox> profilerPanel;
    std::shared_ptr<Axiom::UIPanel> contextMenu = nullptr;
    std::shared_ptr<Axiom::UIPanel> assetPickerMenu = nullptr;
    bool shouldRefreshHierarchy = false;
    bool shouldRefreshInspector = false;

    Axiom::Entity selectedEntity = Axiom::Entity();
    std::unique_ptr<TransformGizmo> transformGizmo;
    std::optional<Math::Vec2> lastHoverUv;
    bool draggingGizmo = false;

    std::unique_ptr<ActionStack> actionStack;
};
