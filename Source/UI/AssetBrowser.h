#pragma once

#include "Asset/AssetManager.h"
#include "Asset/TextureAsset.h"
#include "Asset/UUID.h"
#include "UI/UIElement.h"
#include "UI/UIHorizontalBox.h"
#include "UI/UIScrollBox.h"
#include "UI/UIVerticalBox.h"
#include "UI/UIWrapBox.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class AssetBrowser;

class AssetBrowserItem : public Axiom::UIElement {
  public:
    enum class Kind { Folder, Texture, Mesh, Shader, Data, Other };

    AssetBrowserItem(std::string name, std::string extension, Kind kind, Axiom::UUID uuid, std::shared_ptr<Axiom::TextureAsset> thumbnail);

    Math::Vec2 measure(const Axiom::UIContext& context) override;
    void onRender(const Axiom::UIContext& context, const Math::Rect& scissorRect) override;
    bool onMouseDown(const Axiom::MouseButtonPressedEvent& event) override;
    bool onMouseUp(const Axiom::MouseButtonReleasedEvent& event) override;
    bool onDoubleClick(const Axiom::MouseButtonPressedEvent& event) override;

    std::optional<DragPayload> beginDrag() override;

    void setSelected(bool selected) { isSelected = selected; }
    void setOnClick(std::function<void()> callback) { onClick = std::move(callback); }
    void setOnOpen(std::function<void()> callback) { onOpen = std::move(callback); }

    static constexpr float WIDTH = 88.0f;
    static constexpr float HEIGHT = 96.0f;

  private:
    void renderIcon(const Axiom::UIContext& context, Math::Vec2 position, float size);

  private:
    std::string name;
    std::string extensionLabel;
    Kind kind;
    Axiom::UUID uuid;
    std::shared_ptr<Axiom::TextureAsset> thumbnail;

    bool isSelected = false;
    bool isPressed = false;

    std::function<void()> onClick;
    std::function<void()> onOpen;
};

class AssetBrowser {
  public:
    AssetBrowser(Axiom::AssetManager& assetManager, const Axiom::UITheme& theme, std::filesystem::path rootPath = "project://Assets");

    std::shared_ptr<Axiom::UIElement> getRoot() const { return root; }
    const std::optional<std::filesystem::path>& getSelectedPath() const { return selectedPath; }

    void update();

    void navigateTo(const std::filesystem::path& folder);
    void refresh() { needsRebuild = true; }

  private:
    void rebuildHeader();
    void rebuildGrid();
    static AssetBrowserItem::Kind kindForExtension(const std::string& extension);

  private:
    Axiom::AssetManager& assetManager;
    const Axiom::UITheme& theme;
    std::filesystem::path rootPath;
    std::filesystem::path currentPath;

    std::shared_ptr<Axiom::UIVerticalBox> root;
    std::shared_ptr<Axiom::UIHorizontalBox> breadcrumbRow;
    std::shared_ptr<Axiom::UIScrollBox> scrollBox;
    std::shared_ptr<Axiom::UIWrapBox> grid;
    std::vector<std::shared_ptr<AssetBrowserItem>> items;

    std::optional<std::filesystem::path> selectedPath;
    std::optional<std::filesystem::path> pendingNavigation;
    bool needsRebuild = true;
};
