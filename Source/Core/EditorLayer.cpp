#include "EditorLayer.h"

#include "ECS/Components/TagComponent.h"
#include "Math/Color.h"
#include "Project.h"
#include "UI/InspectorUI.h"
#include "UI/UICollapsableGroup.h"
#include "UI/UIHorizontalBox.h"
#include "UI/UIPanel.h"
#include "UI/UISlot.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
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

    auto mainLayout = std::make_shared<Axiom::UIHorizontalBox>();
    mainLayout->setId("MainHBox");
    mainLayout->setPadding(mainUiContext.theme->containerPadding);
    rootBackGround->addSlot(mainLayout);

    leftPanel = std::make_shared<Axiom::UIPanel>();
    leftPanel->setId("LeftPanel");
    leftPanel->setBackgroundColor(mainUiContext.theme->panelBackgroundColor);
    leftPanel->setPadding(mainUiContext.theme->containerPadding);
    mainLayout->addSlot(leftPanel)
        .setMargin({0.0f, 0.0f, mainUiContext.theme->containerPadding.right, 0.0f})
        .setFixedSize({SIDE_PANEL_WIDTH, -1.0f})
        .setHorizontalAlignment(Axiom::UIAlignment::Start);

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
    mainLayout->addSlot(viewportPanel)
        .setMargin({0.0f, 0.0f, 0.0f, 0.0f})
        .setHorizontalAlignment(Axiom::UIAlignment::Fill)
        .setFill(1.0f)
        .setVerticalAlignment(Axiom::UIAlignment::Fill);

    viewportImage = std::make_shared<Axiom::UIImage>();
    viewportImage->setId("Viewport");
    viewportImage->setPreserveAspect(true);
    viewportPanel->addSlot(viewportImage).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    auto rightPanel = std::make_shared<Axiom::UIPanel>();
    rightPanel->setId("RightPanel");
    rightPanel->setBackgroundColor(mainUiContext.theme->panelBackgroundColor);
    rightPanel->setPadding(mainUiContext.theme->containerPadding);
    mainLayout->addSlot(rightPanel)
        .setMargin({mainUiContext.theme->containerPadding.left, 0.0f, 0.0f, 0.0f})
        .setFixedSize({SIDE_PANEL_WIDTH, -1.0f})
        .setHorizontalAlignment(Axiom::UIAlignment::End);

    inspectorPanel = std::make_shared<Axiom::UIVerticalBox>();
    inspectorPanel->setId("InspectorPanel");
    rightPanel->addSlot(inspectorPanel).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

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

    Axiom::Texture::CreateInfo createInfo = {
        .width = 1920,
        .height = 1080,
        .mipLevels = 1,
        .arrayLayers = 1,
        .format = Axiom::Format::B8G8R8A8Unorm,
        .usage = Axiom::TextureUsage::ColorAttachment | Axiom::TextureUsage::Sampled,
        .aspect = Axiom::TextureAspect::Color,
        .memoryUsage = Axiom::MemoryUsage::GPUOnly,
    };
    Axiom::Texture::CreateInfo depthCreateInfo = {
        .width = 1920,
        .height = 1080,
        .mipLevels = 1,
        .arrayLayers = 1,
        .format = Axiom::Format::D32sFloat,
        .usage = Axiom::TextureUsage::DepthStencilAttachment,
        .aspect = Axiom::TextureAspect::Depth,
        .memoryUsage = Axiom::MemoryUsage::GPUOnly,
    };
    uint32_t frameCount = context().rhi->getFrameCount();

    sceneTextures.resize(frameCount);
    depthTextures.resize(frameCount);

    for (uint32_t i = 0; i < frameCount; ++i) {
        sceneTextures[i] = context().rhi->createTexture(createInfo);
        depthTextures[i] = context().rhi->createTexture(depthCreateInfo);
    }

    editorCamera = std::make_unique<EditorCamera>(Math::Vec3(0.0f, 5.0f, 10.0f), -25.0f);
    editorCamera->setPerspective(45.0f, static_cast<float>(1920) / static_cast<float>(1080), 0.1f, 3000.0f);

    refreshHierarchyPanel();
    refreshInspectorPanel();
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

void EditorLayer::onUpdate() {
    editorCamera->onUpdate(0.125f);
    scene->onUpdate(0.125f);
    float winWidth = context().window->getWidth();
    float winHeight = context().window->getHeight();
    if (shouldRefreshHierarchy) {
        refreshHierarchyPanel();
        shouldRefreshHierarchy = false;
    }
    if (shouldRefreshInspector) {
        refreshInspectorPanel();
        shouldRefreshInspector = false;
    }
    refreshProfilerPanel();
    uiRoot->updateLayout(mainUiContext, Math::Vec2(0, 0), Math::Vec2(winWidth, winHeight));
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
            default:
                return false;
            }
        });
    }
}

void EditorLayer::onRender() {
    uint32_t currentFrameIndex = context().rhi->getCurrentFrameIndex();
    std::shared_ptr<Axiom::Texture> renderTarget = sceneTextures[currentFrameIndex];
    std::shared_ptr<Axiom::Texture> depthTexture = depthTextures[currentFrameIndex];

    Axiom::RenderContext renderContext = {.targetScene = scene.get(),
                                          .viewMatrix = editorCamera->getView(),
                                          .projectionMatrix = editorCamera->getProjection(),
                                          .cameraPosition = editorCamera->getPosition(),
                                          .renderTarget = renderTarget.get(),
                                          .depthTarget = depthTexture.get(),
                                          .shouldDrawSkybox = true,
                                          .shouldDrawGizmos = false,
                                          .shouldDrawWorldGrid = true};

    if (selectedEntity && selectedEntity.hasComponent<Axiom::TransformComponent>()) {
        renderContext.shouldDrawGizmos = true;
        renderContext.gizmosPosition = selectedEntity.getComponent<Axiom::TransformComponent>().position;
    }

    context().sceneRenderer->submitView(renderContext);

    viewportImage->setTexture(renderTarget);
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

void EditorLayer::selectEntity(Axiom::Entity entity) {
    if (selectedEntity == entity) {
        return;
    }
    selectedEntity = entity;
    shouldRefreshHierarchy = true;
    shouldRefreshInspector = true;
}

void EditorLayer::createEmptyEntity() {
    Axiom::Entity newEntity = scene->newEntity();
    newEntity.addComponent<Axiom::TagComponent>({"New Entity"});
    selectedEntity = newEntity;
    shouldRefreshHierarchy = true;
    shouldRefreshInspector = true;
}

void EditorLayer::deleteEntity(Axiom::Entity entity) {
    if (!entity) {
        return;
    }
    if (selectedEntity == entity) {
        selectedEntity = {};
        shouldRefreshInspector = true;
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
            uint32_t id = capturedEntity.getId();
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
