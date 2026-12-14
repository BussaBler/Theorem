#include "EditorLayer.h"

#include "Core/ActionStack.h"
#include "Core/Log.h"
#include "Core/TransformAction.h"
#include "ECS/Components/TagComponent.h"
#include "Event/KeyCodes.h"
#include "Math/AxMath.h"
#include "Math/Color.h"
#include "Math/Ray.h"
#include "Math/Vec.h"
#include "Project.h"
#include "Renderer/Viewport.h"
#include "Tools/TransformGizmo.h"
#include "UI/InspectorUI.h"
#include "UI/UICollapsableGroup.h"
#include "UI/UIHorizontalBox.h"
#include "UI/UIPanel.h"
#include "UI/UISlot.h"
#include "UI/UISplitView.h"
#include "UI/UIViewport.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <ratio>

namespace {
    constexpr float SIDE_PANEL_WIDTH = 320.0f;

    std::shared_ptr<Axiom::UIPanel> makeSectionHeader(const Axiom::UITheme& theme, const std::string& title, std::function<void()> onAdd = {}) {
        auto header = std::make_shared<Axiom::UIPanel>();
        header->setBackgroundColor(theme.headerBackgroundColor);
        header->setPadding(UIEdgeInsets(theme.panelPadding.left, 0.0f, theme.containerPadding.right, 0.0f));

        auto row = std::make_shared<Axiom::UIHorizontalBox>();
        header->addSlot(row).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

        auto titleText = std::make_shared<Axiom::UIText>(title);
        titleText->setTextColor(theme.textMuted);
        row->addSlot(titleText).setFill(1.0f).setHorizontalAlignment(Axiom::UIAlignment::Start).setVerticalAlignment(Axiom::UIAlignment::Center);

        if (onAdd) {
            const float buttonSize = theme.headerRowHeight - 6.0f;
            auto addButton = std::make_shared<Axiom::UIButton>();
            addButton->setText("+");
            addButton->setNormalColor(theme.headerBackgroundColor);
            addButton->setOnClick(std::move(onAdd));
            row->addSlot(addButton).setFixedSize({buttonSize, buttonSize}).setVerticalAlignment(Axiom::UIAlignment::Center);
        }

        return header;
    }

    std::shared_ptr<Axiom::UIText> makeHint(const Axiom::UITheme& theme, const std::string& text) {
        auto hint = std::make_shared<Axiom::UIText>(text);
        hint->setTextColor(theme.textMuted);
        return hint;
    }
} // namespace

EditorLayer::EditorLayer() : Axiom::Layer("EditorLayer") {
}

void EditorLayer::onAttach() {
    AX_LOG_INFO("EditorLayer attached");
    context().window->setSize(1280, 720);
    viewportSize = context().rhi->getCurrentRenderTargetSize();

    mainUiContext = {
        .renderer = context().uiRenderer,
        .theme = &Axiom::UITheme::getDefault(),
        .layer = 0,
    };

    uiRoot = std::make_shared<Axiom::UICanvas>();

    auto rootBackGround = std::make_shared<Axiom::UIPanel>();
    rootBackGround->setId("RootBackground");
    rootBackGround->setBackgroundColor(mainUiContext.theme->windowBackgroundColor);
    uiRoot->addSlot(rootBackGround);

    leftPanel = std::make_shared<Axiom::UIPanel>();
    leftPanel->setId("LeftPanel");
    leftPanel->setBackgroundColor(mainUiContext.theme->panelBackgroundColor);
    leftPanel->setPadding(mainUiContext.theme->containerPadding);

    auto leftVBox = std::make_shared<Axiom::UIVerticalBox>();
    leftPanel->addSlot(leftVBox).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    hierarchyPanel = std::make_shared<Axiom::UIVerticalBox>();
    hierarchyPanel->setId("HierarchyPanel");
    leftVBox->addSlot(hierarchyPanel).setMargin(mainUiContext.theme->itemMargin).setFill(1.0f).setVerticalAlignment(Axiom::UIAlignment::Fill);

    profilerPanel = std::make_shared<Axiom::UIVerticalBox>();
    profilerPanel->setId("ProfilerPanel");
    leftVBox->addSlot(profilerPanel).setMargin(mainUiContext.theme->itemMargin).setVerticalAlignment(Axiom::UIAlignment::End);

    auto viewportPanel = std::make_shared<Axiom::UIPanel>();
    viewportPanel->setId("ViewportPanel");
    viewportPanel->setBackgroundColor(mainUiContext.theme->windowBackgroundColor);

    viewportImage = std::make_shared<Axiom::UIViewport>();
    viewportImage->setId("Viewport");
    viewportImage->setPreserveAspect(false);
    viewportImage->setOnClick([this](Math::Vec2 uv, Axiom::KeyCode button) {
        Math::Ray ray = editorCamera->screenPointToRay(uv);
        if (transformGizmo->hitTest(*editorCamera, ray, uv, viewportImage->getArrangedSize()) != Handle::None) {
            return;
        }
        std::optional<Axiom::RaycastHit> hit = Axiom::Picking::raycast(*scene, *context().assetManager, ray);
        if (hit) {
            selectEntity(scene->getEntity(hit->entityId));
        } else {
            selectEntity({});
        }
    });
    viewportImage->setOnHover([this](Math::Vec2 uv) {
        lastHoverUv = uv;
        updateGizmoHover();
    });
    viewportImage->setOnLeave([this]() {
        lastHoverUv.reset();
        transformGizmo->clearHover();
    });
    viewportImage->setOnPress([this](Math::Vec2 uv, Axiom::KeyCode button) {
        if (button == Axiom::KeyCode::LeftButton) {
            Math::Ray ray = editorCamera->screenPointToRay(uv);
            draggingGizmo = transformGizmo->beginDrag(*editorCamera, ray, uv, viewportImage->getArrangedSize());
        }
    });
    viewportImage->setOnDrag([this](Math::Vec2 uv) {
        if (draggingGizmo) {
            Math::Ray ray = editorCamera->screenPointToRay(uv);
            transformGizmo->drag(*editorCamera, ray, uv, viewportImage->getArrangedSize());
        }
    });
    viewportImage->setOnRelease([this](Math::Vec2 uv, Axiom::KeyCode button) {
        if (button == Axiom::KeyCode::LeftButton && draggingGizmo) {
            transformGizmo->endDrag();
            draggingGizmo = false;
            shouldRefreshInspector = true;
            actionStack->record(std::make_unique<TransformAction>(selectedEntity, transformGizmo->getStartTransform(), transformGizmo->getEndTransform()));
        }
    });
    viewportPanel->addSlot(viewportImage).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    auto assetBrowserPanel = std::make_shared<Axiom::UIPanel>();
    assetBrowserPanel->setId("AssetBrowserPanel");
    assetBrowserPanel->setBackgroundColor(mainUiContext.theme->panelBackgroundColor);
    assetBrowserPanel->setPadding(mainUiContext.theme->containerPadding);
    assetBrowser = std::make_unique<AssetBrowser>(*context().assetManager, *mainUiContext.theme);
    assetBrowserPanel->addSlot(assetBrowser->getRoot()).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    auto rightPanel = std::make_shared<Axiom::UIPanel>();
    rightPanel->setId("RightPanel");
    rightPanel->setBackgroundColor(mainUiContext.theme->panelBackgroundColor);
    rightPanel->setPadding(mainUiContext.theme->containerPadding);

    inspectorPanel = std::make_shared<Axiom::UIVerticalBox>();
    inspectorPanel->setId("InspectorPanel");
    rightPanel->addSlot(inspectorPanel).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    auto centerSplit = std::make_shared<Axiom::UISplitView>(Axiom::SplitDirection::Vertical);
    centerSplit->setFirst(viewportPanel).setSecond(assetBrowserPanel).setFixedPane(1, 220.0f).setMinSizes(200.0f, 100.0f);

    auto rightSplit = std::make_shared<Axiom::UISplitView>(Axiom::SplitDirection::Horizontal);
    rightSplit->setFirst(centerSplit).setSecond(rightPanel).setFixedPane(1, 320.0f).setMinSizes(300.0f, 200.0f);

    auto rootSplit = std::make_shared<Axiom::UISplitView>(Axiom::SplitDirection::Horizontal);
    rootSplit->setFirst(leftPanel).setSecond(rightSplit).setFixedPane(0, 320.0f).setMinSizes(200.0f, 300.0f);

    rootBackGround->addSlot(rootSplit);

    scene = std::make_shared<Axiom::Scene>(*context().componentRegistry);
    Axiom::SceneSerializer sceneSerializer(scene.get());
    ProjectConfig projectConfig = Project::getActive()->getConfig();

    if (Axiom::FileSystem::exists(projectConfig.startScene)) {
        if (!sceneSerializer.deserialize(projectConfig.startScene)) {
            AX_LOG_ERROR("Failed to deserialize the project scene");
        }
    } else {
        // TODO: create a default scene
    }

    Axiom::UUID textureHandle =
        context().assetManager->importAsset("Redstone Block", "project://Assets/Textures/redstone_block.png", Axiom::AssetType::Texture);
    textureAsset = context().assetManager->getAsset<Axiom::TextureAsset>(textureHandle);

    sceneViewport = std::make_unique<Axiom::Viewport>(*context().rhi, Math::uVec2(1920, 1080));

    editorCamera = std::make_unique<EditorCamera>(Math::Vec3(0.0f, 5.0f, 10.0f), -25.0f);
    editorCamera->setPerspective(Math::toRadians(45.0f), sceneViewport->getAspectRatio(), 0.1f, 3000.0f);

    refreshHierarchyPanel();
    refreshInspectorPanel();

    transformGizmo = std::make_unique<TransformGizmo>();
    transformGizmo->setMode(GizmoMode::Rotate);
    actionStack = std::make_unique<ActionStack>();
}

void EditorLayer::onDetach() {
    ProjectConfig projectConfig = Project::getActive()->getConfig();
    Axiom::SceneSerializer sceneSerializer(scene.get());
    sceneSerializer.serialize(projectConfig.startScene);
    context().assetManager->serializeManifest("project://ProjectManifest.json", "project://");
    std::string projectFileName = "project://" + projectConfig.name + ".theorem";
    Project::saveActive(projectFileName);

    AX_LOG_INFO("EditorLayer detached");
}

void EditorLayer::onUpdate(float deltaTime) {
    editorCamera->onUpdate(deltaTime);
    scene->onUpdate(deltaTime);
    updateGizmoHover();
    const float winWidth = context().window->getWidth();
    const float winHeight = context().window->getHeight();
    if (shouldRefreshHierarchy) {
        refreshHierarchyPanel();
        shouldRefreshHierarchy = false;
    }
    if (shouldRefreshInspector) {
        refreshInspectorPanel();
        shouldRefreshInspector = false;
    }
    refreshProfilerPanel();
    assetBrowser->update();
    uiRoot->updateLayout(mainUiContext, Math::Vec2(0, 0), Math::Vec2(winWidth, winHeight));
    context().window->setCursor(uiRoot->getRequestedCursor());

    const float dpiScale = context().window->getWindowDPI() / 96.0f;
    const Math::Vec2 panelSize = viewportImage->getArrangedSize() * dpiScale;
    const Math::uVec2 targetSize(static_cast<uint32_t>(std::round(panelSize.x())), static_cast<uint32_t>(std::round(panelSize.y())));

    if (targetSize.x() > 0 && targetSize.y() > 0 && targetSize != sceneViewport->getSize()) {
        sceneViewport->resize(targetSize);
        editorCamera->setPerspective(Math::toRadians(45.0f), sceneViewport->getAspectRatio(), 0.1f, 3000.0f);
    }
    sceneViewport->beginFrame();
    viewportImage->setTexture(sceneViewport->getColorTarget(context().rhi->getCurrentFrameIndex()));
}

void EditorLayer::onUIRender() {
    mainUiContext.renderer->pushScissorRect({{0, 0}, {context().window->getWidth(), context().window->getHeight()}}, mainUiContext.layer);
    uiRoot->onRender(mainUiContext, Math::Rect({0, 0}, {context().window->getWidth(), context().window->getHeight()}));
    mainUiContext.renderer->popScissorRect(mainUiContext.layer);
}

void EditorLayer::onEvent(Axiom::Event& event) {
    Axiom::EventDispatcher dispatcher(event);

    dispatcher.dispatch<Axiom::MouseButtonPressedEvent>([this](const Axiom::MouseButtonPressedEvent& e) {
        if (e.getMouseButton() == Axiom::KeyCode::RightButton) {
            auto bounds = leftPanel->getArrangedPosition();
            auto size = leftPanel->getArrangedSize();
            float mouseX = e.getMouseX();
            float mouseY = e.getMouseY();

            if (mouseX >= bounds.x() && mouseX <= bounds.x() + size.x() && mouseY >= bounds.y() && mouseY <= bounds.y() + size.y()) {
                spawnHierarchyContextMenu(Math::Vec2(mouseX, mouseY));
                return true;
            }
        }
        return false;
    });

    if (!event.isHandled()) {
        event.handled = uiRoot->onEvent(event);
    }

    if (!event.isHandled() && !uiRoot->hasFocus()) {
        dispatcher.dispatch<Axiom::KeyPressedEvent>([this](const Axiom::KeyPressedEvent& e) {
            switch (e.getKeyCode()) {
            case Axiom::KeyCode::Delete:
            case Axiom::KeyCode::Backspace:
                if (selectedEntity) {
                    deleteEntity(selectedEntity);
                    return true;
                }
                return false;
            case Axiom::KeyCode::Escape:
                if (selectedEntity) {
                    selectEntity({});
                    return true;
                }
                return false;
            case Axiom::KeyCode::Z:
                if (e.hasPrimaryModifier()) {
                    if (e.hasModifier(Axiom::KeyModifier::Shift)) {
                        actionStack->redo();
                    } else {
                        actionStack->undo();
                    }
                    shouldRefreshInspector = true;
                    shouldRefreshHierarchy = true;
                    return true;
                }
                return false;
            case Axiom::KeyCode::W:
            case Axiom::KeyCode::E:
            case Axiom::KeyCode::R:
                if (e.hasPrimaryModifier() || Axiom::Input::isMouseButtonPressed(Axiom::KeyCode::RightButton)) {
                    return false;
                }
                transformGizmo->setMode(e.getKeyCode() == Axiom::KeyCode::W   ? GizmoMode::Translate
                                        : e.getKeyCode() == Axiom::KeyCode::E ? GizmoMode::Rotate
                                                                              : GizmoMode::Scale);
                updateGizmoHover();
                return true;
            default:
                return false;
            }
        });
    }
}

void EditorLayer::onRender() {
    const uint32_t currentFrameIndex = context().rhi->getCurrentFrameIndex();

    Axiom::RenderContext renderContext = {.targetScene = scene.get(),
                                          .viewMatrix = editorCamera->getView(),
                                          .projectionMatrix = editorCamera->getProjection(),
                                          .cameraPosition = editorCamera->getPosition(),
                                          .renderTarget = sceneViewport->getColorTarget(currentFrameIndex),
                                          .depthTarget = sceneViewport->getDepthTarget(currentFrameIndex),
                                          .shouldDrawSkybox = true,
                                          .shouldDrawDebug = false,
                                          .shouldDrawWorldGrid = true};

    if (selectedEntity && selectedEntity.hasComponent<Axiom::TransformComponent>()) {
        renderContext.shouldDrawDebug = true;
        transformGizmo->draw(context().sceneRenderer->getDebugRenderer(), *editorCamera);
    }

    context().sceneRenderer->submitView(renderContext);

    viewportImage->setTexture(sceneViewport->getColorTarget(currentFrameIndex));
}

void EditorLayer::refreshHierarchyPanel() {
    const Axiom::UITheme& theme = *mainUiContext.theme;

    hierarchyPanel->clearSlots();
    hierarchyButtons.clear();

    hierarchyPanel->addSlot(makeSectionHeader(theme, "Hierarchy", [this]() { createEmptyEntity(); }))
        .setFixedSize({-1.0f, theme.headerRowHeight})
        .setMargin(theme.itemMargin)
        .setHorizontalAlignment(Axiom::UIAlignment::Fill)
        .setVerticalAlignment(Axiom::UIAlignment::Start);

    bool hasEntities = false;
    Axiom::View entityView = scene->view<Axiom::TagComponent>();
    for (uint32_t entityId : entityView) {
        hasEntities = true;
        Axiom::Entity entity = scene->getEntity(entityId);
        auto& tagComponent = entity.getComponent<Axiom::TagComponent>();
        const bool isSelected = selectedEntity == entity;

        auto row = std::make_shared<Axiom::UIHorizontalBox>();

        auto entityButton = std::make_shared<Axiom::UIButton>();
        entityButton->setText(tagComponent.tag);
        entityButton->setId("Entity_" + std::to_string(entityId));
        entityButton->setTextAlignment(Axiom::UIAlignment::Start);
        if (isSelected) {
            entityButton->setNormalColor(theme.accentColor).setHoverColor(theme.accentHoverColor);
        } else {
            entityButton->setNormalColor(theme.panelBackgroundColor);
        }
        entityButton->setOnClick([this, entity]() { selectEntity(entity); });
        hierarchyButtons[entityId] = entityButton;

        row->addSlot(entityButton).setFill(1.0f).setFixedSize({-1.0f, theme.defaultRowHeight}).setVerticalAlignment(Axiom::UIAlignment::Start);

        auto deleteButton = std::make_shared<Axiom::UIButton>();
        deleteButton->setText("x");
        deleteButton->setTextColor(theme.textMuted);
        deleteButton->setNormalColor(isSelected ? theme.accentColor : theme.panelBackgroundColor);
        deleteButton->setHoverColor(Axiom::Color(0.70f, 0.20f, 0.24f));
        deleteButton->setActiveColor(Axiom::Color(0.55f, 0.14f, 0.18f));
        deleteButton->setOnClick([this, entity]() { deleteEntity(entity); });

        row->addSlot(deleteButton).setFixedSize({theme.defaultRowHeight, theme.defaultRowHeight}).setVerticalAlignment(Axiom::UIAlignment::Start);

        hierarchyPanel->addSlot(row).setMargin({0.0f, 0.0f, 0.0f, 2.0f}).setVerticalAlignment(Axiom::UIAlignment::Start);
    }

    if (!hasEntities) {
        hierarchyPanel->addSlot(makeHint(theme, "No entities. Press + to create one."))
            .setMargin({theme.panelPadding.left, theme.containerPadding.top, 0.0f, 0.0f})
            .setFixedSize({-1.0f, theme.defaultRowHeight})
            .setVerticalAlignment(Axiom::UIAlignment::Start);
    }
}

void EditorLayer::updateGizmoHover() {
    if (!lastHoverUv) {
        return;
    }
    const Math::Ray ray = editorCamera->screenPointToRay(*lastHoverUv);
    transformGizmo->updateHover(*editorCamera, ray, *lastHoverUv, viewportImage->getArrangedSize());
}

void EditorLayer::selectEntity(Axiom::Entity entity) {
    if (selectedEntity == entity) {
        return;
    }
    selectedEntity = entity;
    shouldRefreshHierarchy = true;
    shouldRefreshInspector = true;
    transformGizmo->setTarget(entity);
}

void EditorLayer::createEmptyEntity() {
    Axiom::Entity newEntity = scene->newEntity();
    newEntity.addComponent<Axiom::TagComponent>({"New Entity"});
    selectedEntity = newEntity;
    shouldRefreshHierarchy = true;
    shouldRefreshInspector = true;
    transformGizmo->setTarget(newEntity);
}

void EditorLayer::deleteEntity(Axiom::Entity entity) {
    if (!entity) {
        return;
    }
    if (selectedEntity == entity) {
        selectedEntity = {};
        shouldRefreshInspector = true;
        transformGizmo->setTarget({});
    }
    scene->deleteEntity(entity);
    shouldRefreshHierarchy = true;
}

void EditorLayer::refreshInspectorPanel() {
    const Axiom::UITheme& theme = *mainUiContext.theme;

    inspectorPanel->clearSlots();
    inspectorPanel->addSlot(makeSectionHeader(theme, "Inspector"))
        .setFixedSize({-1.0f, theme.headerRowHeight})
        .setMargin(theme.itemMargin)
        .setHorizontalAlignment(Axiom::UIAlignment::Fill)
        .setVerticalAlignment(Axiom::UIAlignment::Start);

    if (!selectedEntity) {
        inspectorPanel->addSlot(makeHint(theme, "Select an entity to edit it."))
            .setMargin({theme.panelPadding.left, theme.containerPadding.top, 0.0f, 0.0f})
            .setFixedSize({-1.0f, theme.defaultRowHeight})
            .setVerticalAlignment(Axiom::UIAlignment::Start);
        return;
    }

    if (selectedEntity.hasComponent<Axiom::TagComponent>()) {
        auto tagRow = std::make_shared<Axiom::UIHorizontalBox>();
        tagRow->setPadding({theme.panelPadding.left, 0.0f, 0.0f, 0.0f});

        auto label = std::make_shared<Axiom::UIText>("Name");
        label->setTextColor(theme.textMuted);
        tagRow->addSlot(label).setFixedSize({120.0f, -1.0f}).setHorizontalAlignment(Axiom::UIAlignment::Start).setVerticalAlignment(Axiom::UIAlignment::Center);

        auto nameInput = std::make_shared<Axiom::UITextInput>();

        Axiom::Entity capturedEntity = selectedEntity;
        nameInput->setValueGetter([capturedEntity]() { return capturedEntity.getComponent<Axiom::TagComponent>().tag; });
        nameInput->setValueSetter([this, capturedEntity](const std::string& v) mutable {
            capturedEntity.getComponent<Axiom::TagComponent>().tag = v;
            uint32_t id = capturedEntity.getHandle();
            if (hierarchyButtons.find(id) != hierarchyButtons.end()) {
                hierarchyButtons[id]->setText(v);
            }
        });
        tagRow->addSlot(nameInput).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f).setVerticalAlignment(Axiom::UIAlignment::Center);
        inspectorPanel->addSlot(tagRow).setMargin({0.0f, 0.0f, 0.0f, 8.0f}).setVerticalAlignment(Axiom::UIAlignment::Start);
    }

    for (const auto& componentType : scene->getComponentRegistry().all()) {
        if (componentType->has(selectedEntity)) {
            auto componentGroup = std::make_shared<Axiom::UICollapsableGroup>(componentType->getName());
            componentGroup->setPadding({theme.panelPadding.left, 0.0f, 0.0f, 0.0f});

            for (const auto& field : componentType->getFields()) {
                auto fieldUI = InspectorUI::createFieldUI(selectedEntity, field, mainUiContext.theme, *context().window, *context().assetManager);
                if (fieldUI) {
                    auto row = std::make_shared<Axiom::UIHorizontalBox>();
                    row->addSlot(fieldUI).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
                    componentGroup->addSlot(row).setMargin({0.0f, 0.0f, 0.0f, 2.0f});
                }
            }
            inspectorPanel->addSlot(componentGroup).setMargin(theme.itemMargin).setVerticalAlignment(Axiom::UIAlignment::Start);
        }
    }

    auto addComponentGroup = std::make_shared<Axiom::UICollapsableGroup>("+ Add Component");
    addComponentGroup->setPadding({theme.panelPadding.left, 0.0f, 0.0f, 0.0f});

    auto createAddButton = [this](const std::string& name, auto checkHas, auto addComp) {
        auto btn = std::make_shared<Axiom::UIButton>();
        btn->setText(name);
        btn->setTextAlignment(Axiom::UIAlignment::Start);
        btn->setOnClick([this, checkHas, addComp]() {
            if (!checkHas()) {
                addComp();
                shouldRefreshInspector = true;
            }
        });
        return btn;
    };

    for (const auto& componentType : scene->getComponentRegistry().all()) {
        if (componentType->has(selectedEntity)) {
            continue;
        }

        addComponentGroup
            ->addSlot(createAddButton(
                componentType->getName(), [selectedEntity = this->selectedEntity, &componentType]() { return componentType->has(selectedEntity); },
                [selectedEntity = this->selectedEntity, &componentType]() { componentType->add(selectedEntity); }))
            .setMargin({0.0f, 0.0f, 0.0f, 2.0f})
            .setHorizontalAlignment(Axiom::UIAlignment::Fill);
    }
    inspectorPanel->addSlot(addComponentGroup).setVerticalAlignment(Axiom::UIAlignment::Start);
}

void EditorLayer::spawnHierarchyContextMenu(Math::Vec2 spawnPos) {
    contextMenu = std::make_shared<Axiom::UIPanel>();
    contextMenu->setBackgroundColor(mainUiContext.theme->panelBackgroundColor);

    auto createBtn = std::make_shared<Axiom::UIButton>();
    createBtn->setText("Create Empty Entity");
    createBtn->setTextAlignment(Axiom::UIAlignment::Start);
    createBtn->setNormalColor(mainUiContext.theme->panelBackgroundColor);
    createBtn->setOnClick([this]() {
        createEmptyEntity();
        uiRoot->closePopup();
    });

    contextMenu->addSlot(createBtn).setMargin(mainUiContext.theme->containerPadding);
    uiRoot->openPopup(contextMenu, spawnPos);
}

void EditorLayer::refreshProfilerPanel() {
    const auto& profiles = Axiom::Profiler::getProfiles();

    if (profilerPanel->getSlots().size() != profiles.size() + 1) {
        profilerPanel->clearSlots();

        const Axiom::UITheme& theme = *mainUiContext.theme;
        profilerPanel->addSlot(makeSectionHeader(theme, "Profiler"))
            .setFixedSize({-1.0f, theme.headerRowHeight})
            .setMargin(theme.itemMargin)
            .setHorizontalAlignment(Axiom::UIAlignment::Fill)
            .setVerticalAlignment(Axiom::UIAlignment::Start);

        for (size_t i = 0; i < profiles.size(); i++) {
            auto label = std::make_shared<Axiom::UIText>("");
            label->setTextColor(theme.textMuted);
            profilerPanel->addSlot(label)
                .setMargin({theme.panelPadding.left, 0.0f, 0.0f, 0.0f})
                .setFixedSize({-1.0f, 20.0f})
                .setVerticalAlignment(Axiom::UIAlignment::Start);
        }
    }

    auto slots = profilerPanel->getSlots();
    for (size_t i = 0; i < profiles.size(); ++i) {
        auto ms = std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(profiles[i].duration);
        auto labelText = std::format("{}: {:.4f} ms", profiles[i].name, ms.count());
        auto textWidget = std::static_pointer_cast<Axiom::UIText>(slots[i + 1].content);
        textWidget->setText(labelText);
    }
}
