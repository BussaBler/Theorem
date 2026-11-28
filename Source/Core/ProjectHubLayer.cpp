#include "ProjectHubLayer.h"

#include "Core/Log.h"
#include "EditorLayer.h"
#include "Project.h"
#include "UI/UIElement.h"
#include "UI/UISlot.h"
#include "Utils/FileSystem.h"
#include "Utils/JSONValue.h"
#include "Utils/Serializer.h"

#include <filesystem>
#include <string>

ProjectHubLayer::ProjectHubLayer() : Axiom::Layer("ProjectHubLayer") {
}

void ProjectHubLayer::onAttach() {
    AX_LOG_INFO("Project Hub Layer Attached");
    hubUiContext = {.renderer = context().uiRenderer, .theme = &Axiom::UITheme::getDefault(), .layer = 0};

    loadRecentProjects();
    buildUI();
}

void ProjectHubLayer::onDetach() {
    AX_LOG_INFO("Project Hub Layer Detached");
}

void ProjectHubLayer::onUpdate() {
    float winWidth = context().window->getWidth();
    float winHeight = context().window->getHeight();
    uiRoot->updateLayout(hubUiContext, Math::Vec2::zero(), Math::Vec2(winWidth, winHeight));
}

void ProjectHubLayer::onUIRender() {
    hubUiContext.renderer->pushScissorRect({{0, 0}, {context().window->getWidth(), context().window->getHeight()}}, hubUiContext.layer);
    uiRoot->onRender(hubUiContext, {{0, 0}, {context().window->getWidth(), context().window->getHeight()}});
    hubUiContext.renderer->popScissorRect(hubUiContext.layer);
}

void ProjectHubLayer::onEvent(Axiom::Event& event) {
    uiRoot->onEvent(event);
}

void ProjectHubLayer::onRender() {
}

void ProjectHubLayer::buildUI() {
    uiRoot = std::make_shared<Axiom::UICanvas>();

    auto background = std::make_shared<Axiom::UIPanel>();
    background->setBackgroundColor(hubUiContext.theme->windowBackgroundColor);
    uiRoot->addSlot(background);

    auto hubWindow = std::make_shared<Axiom::UIVerticalBox>();
    hubWindow->setPadding(hubUiContext.theme->containerPadding);
    background->addSlot(hubWindow)
        .setFixedSize({360.0f, -1.0f})
        .setHorizontalAlignment(Axiom::UIAlignment::Center)
        .setVerticalAlignment(Axiom::UIAlignment::Center);

    auto titleText = std::make_shared<Axiom::UIText>("Theorem Engine");
    hubWindow->addSlot(titleText).setFixedSize({-1.0f, 30.0f}).setHorizontalAlignment(Axiom::UIAlignment::Center).setMargin({0.0f, 0.0f, 0.0f, 24.0f});

    projectListPanel = std::make_shared<Axiom::UIVerticalBox>();
    hubWindow->addSlot(projectListPanel).setVerticalAlignment(Axiom::UIAlignment::Start);

    auto recentLabel = std::make_shared<Axiom::UIText>("Recent Projects");
    recentLabel->setTextColor(hubUiContext.theme->textMuted);
    projectListPanel->addSlot(recentLabel)
        .setMargin(hubUiContext.theme->itemMargin)
        .setFixedSize({-1.0f, 20.0f})
        .setVerticalAlignment(Axiom::UIAlignment::Start);

    for (const auto& project : recentProjects) {
        auto projectBtn = std::make_shared<Axiom::UIButton>();
        projectBtn->setText(project.name);
        projectBtn->setTextAlignment(Axiom::UIAlignment::Start);
        projectBtn->setOnClick([this, project]() { openProject(project.path); });
        projectListPanel->addSlot(projectBtn)
            .setMargin({0.0f, 0.0f, 0.0f, 4.0f})
            .setFixedSize({-1.0f, 32.0f})
            .setVerticalAlignment(Axiom::UIAlignment::Start);
    }

    if (recentProjects.empty()) {
        auto emptyText = std::make_shared<Axiom::UIText>("No recent projects yet.");
        emptyText->setTextColor(hubUiContext.theme->textMuted);
        projectListPanel->addSlot(emptyText).setMargin(hubUiContext.theme->containerPadding).setVerticalAlignment(Axiom::UIAlignment::Start);
    }

    auto browseBtn = std::make_shared<Axiom::UIButton>();
    browseBtn->setText("Open Project Folder...");
    browseBtn->setNormalColor(hubUiContext.theme->accentColor);
    browseBtn->setOnClick([this]() {
        std::optional<std::filesystem::path> selectedFolder = Axiom::FileDialogs::openFolder("Select a Project Folder");
        if (selectedFolder.has_value()) {
            openProject(selectedFolder.value());
        }
    });
    hubWindow->addSlot(browseBtn).setMargin({0.0f, 24.0f, 0.0f, 0.0f}).setFixedSize({-1.0f, 40.0f}).setVerticalAlignment(Axiom::UIAlignment::Start);
}

void ProjectHubLayer::loadRecentProjects() {
    recentProjects.clear();
    std::filesystem::path recentProjectsPath = "app://RecentProjects.json";

    if (Axiom::FileSystem::exists(recentProjectsPath)) {
        std::string jsonStr = Axiom::FileSystem::readFileStr(recentProjectsPath);
        auto rootValue = Axiom::Serializer::deserializeJSON(jsonStr);
        if (rootValue) {
            if (rootValue.value()["Projects"].is<Axiom::JSONValue::Array>()) {
                for (const auto& projectValue : rootValue.value()["Projects"].get<Axiom::JSONValue::Array>()) {
                    auto projName = projectValue["Name"].text();
                    auto projPath = projectValue["Path"].text();
                    if (!projName || !projPath) {
                        continue;
                    }

                    recentProjects.emplace_back(projName.value(), projPath.value());
                }
            }
        }
    }
}

void ProjectHubLayer::addToRecentProjects(const std::string& name, const std::filesystem::path& filePath) {
    recentProjects.erase(std::remove_if(recentProjects.begin(), recentProjects.end(), [&](const RecentProject& data) { return data.path == filePath; }),
                         recentProjects.end());

    recentProjects.insert(recentProjects.begin(), {name, filePath});

    if (recentProjects.size() > 5) {
        recentProjects.pop_back();
    }

    Axiom::JSONValue root = Axiom::JSONValue::Objects{};
    Axiom::JSONValue& projectsArray = root["Projects"];
    projectsArray = Axiom::JSONValue::Array{};

    for (const auto& project : recentProjects) {
        Axiom::JSONValue projectValue = Axiom::JSONValue::Objects{};
        projectValue["Name"] = project.name;
        projectValue["Path"] = project.path.string();
        projectsArray.append(projectValue);
    }

    Axiom::FileSystem::writeFile("app://RecentProjects.json", Axiom::Serializer::serializeJSON(root));
}

void ProjectHubLayer::openProject(const std::filesystem::path& projectPath) {
    Axiom::FileSystem::mount("project://", projectPath);

    if (!Axiom::FileSystem::exists("project://Scenes")) {
        Axiom::FileSystem::createDirectory("project://Scenes");
    }
    if (!Axiom::FileSystem::exists("project://Assets")) {
        Axiom::FileSystem::createDirectory("project://Assets");
    }

    std::vector<Axiom::FileInfo> files = Axiom::FileSystem::getDirectory(projectPath);
    std::filesystem::path projectFilePath = "";
    for (const auto& file : files) {
        if (file.isDirectory) {
            continue;
        }
        if (file.extension.compare(".theorem") == 0) {
            projectFilePath = "project://" + file.name;
            break;
        }
    }

    if (!projectFilePath.empty()) {
        AX_LOG_INFO("Loading project: {}", projectFilePath.string());
        Project::load(projectFilePath);
    } else {
        AX_LOG_INFO("Initializing a new project...");
        std::string defaultName = projectPath.filename().string();
        Project::createNew(defaultName, "project://");
    }

    std::filesystem::path manifestPath = "project://ProjectManifest.json";
    if (Axiom::FileSystem::exists(manifestPath)) {
        AX_LOG_INFO("Loading project assets...");
        context().assetManager->deserializeManifest(manifestPath);
    } else {
        AX_LOG_INFO("Creating a new project asset manifest");
    }

    addToRecentProjects(Project::getActive()->getConfig().name, projectPath);

    transitionTo<EditorLayer>();
}
