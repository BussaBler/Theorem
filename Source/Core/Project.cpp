#include "Project.h"

#include "Core/Log.h"
#include "Utils/FileSystem.h"
#include "Utils/JSONValue.h"
#include "Utils/Serializer.h"

#include <filesystem>
#include <memory>
#include <string>

std::shared_ptr<Project> Project::activeProject = nullptr;

std::shared_ptr<Project> Project::load(const std::filesystem::path& projectPath) {
    if (!Axiom::FileSystem::exists(projectPath)) {
        AX_LOG_ERROR("Project file not found: {}", projectPath.generic_string());
        return nullptr;
    }

    std::string projectJsonStr = Axiom::FileSystem::readFileStr(projectPath);
    auto projectRoot = Axiom::Serializer::deserializeJSON(projectJsonStr);

    if (!projectRoot) {
        AX_LOG_ERROR("Faile to deserialize project JSON: {}", projectRoot.error());
        return nullptr;
    }

    std::shared_ptr<Project> project = std::make_shared<Project>();

    if (projectRoot.value()["Project"].is<Axiom::JSONValue::Objects>()) {
        const Axiom::JSONValue& configValue = projectRoot.value()["Project"];
        auto nameValue = configValue.find("Name")->text();
        auto startSceneValue = configValue.find("StartScene")->text();
        auto assetDirValue = configValue.find("AssetDirectory")->text();
        if (!nameValue || !startSceneValue || !assetDirValue) {
            AX_LOG_ERROR("Inavlid JSON for Project");
            return nullptr;
        }
        project->config.name = nameValue.value();
        project->config.startScene = startSceneValue.value();
        project->config.assetDir = assetDirValue.value();
    }

    activeProject = project;
    return activeProject;
}

std::shared_ptr<Project> Project::createNew(const std::string& name, const std::filesystem::path& projectPath) {
    std::shared_ptr<Project> project = std::make_shared<Project>();
    project->config.name = name;

    activeProject = project;

    std::filesystem::path projectFilePath = projectPath / (name + ".theorem");
    saveActive(projectFilePath);

    return activeProject;
}

void Project::saveActive(const std::filesystem::path& filePath) {
    if (!activeProject) {
        AX_LOG_WARN("No active project to save");
        return;
    }

    Axiom::JSONValue projectRoot = Axiom::JSONValue::Objects{};
    Axiom::JSONValue& configNode = projectRoot["Project"];
    configNode = Axiom::JSONValue::Objects{};
    configNode["Name"] = activeProject->config.name;
    configNode["StartScene"] = activeProject->config.startScene;
    configNode["AssetDirectory"] = activeProject->config.assetDir;
    Axiom::FileSystem::writeFile(filePath, Axiom::Serializer::serializeJSON(projectRoot));
}
