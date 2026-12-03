#include "AssetBrowser.h"

#include "Asset/AssetManager.h"
#include "Asset/TextureAsset.h"
#include "Asset/UUID.h"
#include "Core/Log.h"
#include "Event/KeyCodes.h"
#include "Event/MouseEvent.h"
#include "Renderer/Texture.h"
#include "UI/UIButton.h"
#include "UI/UIElement.h"
#include "UI/UIPanel.h"
#include "UI/UISlot.h"
#include "UI/UIText.h"
#include "Utils/FileSystem.h"
#include "Utils/PlatformShell.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <unordered_map>

namespace {
    constexpr float ICON_SIZE = 56.0f;

    std::string toLower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    std::string toUpper(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return text;
    }
} // namespace

AssetBrowserItem::AssetBrowserItem(std::string name, std::string extension, Kind kind, Axiom::UUID uuid, std::shared_ptr<Axiom::TextureAsset> thumbnail)
    : name(std::move(name)), kind(kind), uuid(uuid), thumbnail(std::move(thumbnail)) {
    extensionLabel = toUpper(extension.empty() ? std::string("FILE") : extension.substr(extension.front() == '.' ? 1 : 0, 4));
}

Math::Vec2 AssetBrowserItem::measure(const Axiom::UIContext& context) {
    desiredSize = Math::Vec2(WIDTH, HEIGHT);
    return desiredSize;
}

void AssetBrowserItem::renderIcon(const Axiom::UIContext& context, Math::Vec2 position, float size) {
    const Axiom::UITheme& theme = *context.theme;

    if (thumbnail && thumbnail->getTexture()) {
        context.renderer->addImageQuad(position, Math::Vec2(size), thumbnail->getTexture(), context.layer);
        return;
    }

    if (kind == Kind::Folder) {
        const float tabHeight = size * 0.14f;
        context.renderer->addBasicQuad(position + Math::Vec2(0.0f, size * 0.12f), Math::Vec2(size * 0.45f, tabHeight + 4.0f), theme.goldAccent,
                                       Math::Vec4(3.0f), context.layer);
        context.renderer->addBasicQuad(position + Math::Vec2(0.0f, size * 0.12f + tabHeight), Math::Vec2(size, size * 0.7f), theme.goldAccent, Math::Vec4(4.0f),
                                       context.layer);
        return;
    }

    Axiom::Color tileColor = theme.controlActiveColor;
    switch (kind) {
    case Kind::Texture:
        tileColor = Axiom::Color(0.25f, 0.55f, 0.35f);
        break;
    case Kind::Mesh:
        tileColor = Axiom::Color(0.25f, 0.42f, 0.70f);
        break;
    case Kind::Shader:
        tileColor = theme.accentColor;
        break;
    case Kind::Data:
        tileColor = Axiom::Color(0.40f, 0.40f, 0.45f);
        break;
    default:
        break;
    }
    const Math::Vec2 tilePos = position + Math::Vec2(size * 0.1f, 0.0f);
    const Math::Vec2 tileSize(size * 0.8f, size);
    context.renderer->addBasicQuad(tilePos, tileSize, tileColor, Math::Vec4(4.0f), context.layer);

    const float labelWidth = context.renderer->calculateTextWidth(extensionLabel, theme.fontSize);
    const float labelY = context.renderer->getCenteredTextOffset(tileSize.y(), theme.fontSize);
    context.renderer->addText(extensionLabel, tilePos + Math::Vec2((tileSize.x() - labelWidth) * 0.5f, labelY), theme.fontSize, theme.textPrimary,
                              context.layer);
}

void AssetBrowserItem::onRender(const Axiom::UIContext& context, const Math::Rect& scissorRect) {
    const Axiom::UITheme& theme = *context.theme;

    if (isSelected || isHovered) {
        const Axiom::Color background = isSelected ? theme.accentColor : theme.controlHoverColor;
        context.renderer->addBasicQuad(arrangedPosition, arrangedSize, background, theme.borderRadius, context.layer);
    }

    const Math::Vec2 iconPos = arrangedPosition + Math::Vec2((arrangedSize.x() - ICON_SIZE) * 0.5f, 6.0f);
    renderIcon(context, iconPos, ICON_SIZE);

    const float maxTextWidth = arrangedSize.x() - 8.0f;
    const std::string shown = context.renderer->truncateText(name, maxTextWidth, theme.fontSize);
    const float textWidth = context.renderer->calculateTextWidth(shown, theme.fontSize);
    const float textTop = iconPos.y() + ICON_SIZE + 4.0f;
    const float textBoxHeight = arrangedPosition.y() + arrangedSize.y() - textTop;
    const float textY = textTop + context.renderer->getCenteredTextOffset(textBoxHeight, theme.fontSize);
    context.renderer->addText(shown, Math::Vec2(arrangedPosition.x() + (arrangedSize.x() - textWidth) * 0.5f, textY), theme.fontSize,
                              isSelected ? theme.textPrimary : theme.textMuted, context.layer);
}

bool AssetBrowserItem::onMouseDown(const Axiom::MouseButtonPressedEvent& event) {
    if (event.getMouseButton() != Axiom::KeyCode::LeftButton) {
        return false;
    }
    isPressed = true;
    return true;
}

bool AssetBrowserItem::onMouseUp(const Axiom::MouseButtonReleasedEvent& event) {
    if (!isPressed) {
        return false;
    }
    isPressed = false;
    if (!isHovered) {
        return true;
    }

    if (onClick) {
        onClick();
    }
    return true;
}

bool AssetBrowserItem::onDoubleClick(const Axiom::MouseButtonPressedEvent& event) {
    if (onOpen) {
        onOpen();
    }
    return true;
}

std::optional<Axiom::UIElement::DragPayload> AssetBrowserItem::beginDrag() {
    if (kind == Kind::Folder || !uuid.isValid()) {
        return std::nullopt;
    }
    Axiom::Texture* icon = thumbnail ? thumbnail->getTexture() : nullptr;
    return DragPayload{.type = DragPayloadType::Asset, .label = name, .data = uuid, .icon = icon};
}

AssetBrowser::AssetBrowser(Axiom::AssetManager& assetManager, const Axiom::UITheme& theme, std::filesystem::path rootPath)
    : assetManager(assetManager), theme(theme), rootPath(rootPath), currentPath(std::move(rootPath)) {
    root = std::make_shared<Axiom::UIVerticalBox>();
    root->setId("AssetBrowser");

    auto header = std::make_shared<Axiom::UIPanel>();
    header->setBackgroundColor(theme.headerBackgroundColor);
    header->setPadding(UIEdgeInsets(theme.panelPadding.left, 0.0f, theme.containerPadding.right, 0.0f));
    root->addSlot(header)
        .setFixedSize({-1.0f, theme.headerRowHeight})
        .setMargin(theme.itemMargin)
        .setHorizontalAlignment(Axiom::UIAlignment::Fill)
        .setVerticalAlignment(Axiom::UIAlignment::Start);

    auto headerRow = std::make_shared<Axiom::UIHorizontalBox>();
    header->addSlot(headerRow).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    auto title = std::make_shared<Axiom::UIText>("Assets");
    title->setTextColor(theme.textMuted);
    headerRow->addSlot(title).setMargin({0.0f, 0.0f, 12.0f, 0.0f}).setVerticalAlignment(Axiom::UIAlignment::Center);

    breadcrumbRow = std::make_shared<Axiom::UIHorizontalBox>();
    headerRow->addSlot(breadcrumbRow).setFill(1.0f).setHorizontalAlignment(Axiom::UIAlignment::Start).setVerticalAlignment(Axiom::UIAlignment::Center);

    auto refreshButton = std::make_shared<Axiom::UIButton>();
    refreshButton->setText("Refresh");
    refreshButton->setNormalColor(theme.headerBackgroundColor);
    refreshButton->setOnClick([this]() { refresh(); });
    headerRow->addSlot(refreshButton).setFixedSize({-1.0f, theme.headerRowHeight - 6.0f}).setVerticalAlignment(Axiom::UIAlignment::Center);

    scrollBox = std::make_shared<Axiom::UIScrollBox>();
    root->addSlot(scrollBox).setFill(1.0f).setHorizontalAlignment(Axiom::UIAlignment::Fill).setVerticalAlignment(Axiom::UIAlignment::Fill);

    grid = std::make_shared<Axiom::UIWrapBox>(Math::Vec2(AssetBrowserItem::WIDTH, AssetBrowserItem::HEIGHT), 6.0f);
    grid->setPadding(theme.containerPadding);
    scrollBox->addSlot(grid).setHorizontalAlignment(Axiom::UIAlignment::Fill);
}

void AssetBrowser::navigateTo(const std::filesystem::path& folder) {
    pendingNavigation = folder;
}

void AssetBrowser::update() {
    if (pendingNavigation) {
        currentPath = *pendingNavigation;
        pendingNavigation.reset();
        selectedPath.reset();
        needsRebuild = true;
    }
    if (needsRebuild) {
        needsRebuild = false;
        rebuildHeader();
        rebuildGrid();
    }
}

void AssetBrowser::rebuildHeader() {
    breadcrumbRow->clearSlots();

    std::vector<std::filesystem::path> crumbs = {rootPath};
    const std::filesystem::path relative = currentPath.lexically_relative(rootPath);
    std::filesystem::path accumulated = rootPath;
    if (!relative.empty() && relative != ".") {
        for (const auto& part : relative) {
            accumulated /= part;
            crumbs.push_back(accumulated);
        }
    }

    for (size_t i = 0; i < crumbs.size(); i++) {
        if (i > 0) {
            auto separator = std::make_shared<Axiom::UIText>(">");
            separator->setTextColor(theme.textMuted);
            breadcrumbRow->addSlot(separator).setMargin({4.0f, 0.0f, 4.0f, 0.0f}).setVerticalAlignment(Axiom::UIAlignment::Center);
        }

        const bool isCurrent = i + 1 == crumbs.size();
        auto crumb = std::make_shared<Axiom::UIButton>();
        crumb->setText(i == 0 ? std::string("Assets") : crumbs[i].filename().string());
        crumb->setNormalColor(theme.headerBackgroundColor);
        crumb->setTextColor(isCurrent ? theme.textPrimary : theme.textMuted);
        const std::filesystem::path target = crumbs[i];
        crumb->setOnClick([this, target]() { navigateTo(target); });
        breadcrumbRow->addSlot(crumb).setFixedSize({-1.0f, theme.headerRowHeight - 6.0f}).setVerticalAlignment(Axiom::UIAlignment::Center);
    }
}

AssetBrowserItem::Kind AssetBrowser::kindForExtension(const std::string& extension) {
    static const std::unordered_map<std::string, AssetBrowserItem::Kind> kinds = {
        {".png", AssetBrowserItem::Kind::Texture}, {".jpg", AssetBrowserItem::Kind::Texture}, {".jpeg", AssetBrowserItem::Kind::Texture},
        {".tga", AssetBrowserItem::Kind::Texture}, {".bmp", AssetBrowserItem::Kind::Texture}, {".hdr", AssetBrowserItem::Kind::Texture},
        {".obj", AssetBrowserItem::Kind::Mesh},    {".gltf", AssetBrowserItem::Kind::Mesh},   {".glb", AssetBrowserItem::Kind::Mesh},
        {".fbx", AssetBrowserItem::Kind::Mesh},    {".axs", AssetBrowserItem::Kind::Shader},  {".glsl", AssetBrowserItem::Kind::Shader},
        {".json", AssetBrowserItem::Kind::Data},   {".axmat", AssetBrowserItem::Kind::Data},  {".scene", AssetBrowserItem::Kind::Data},
    };
    auto it = kinds.find(toLower(extension));
    return it != kinds.end() ? it->second : AssetBrowserItem::Kind::Other;
}

void AssetBrowser::rebuildGrid() {
    grid->clearSlots();
    items.clear();

    std::vector<Axiom::FileInfo> entries = Axiom::FileSystem::getDirectory(currentPath);
    std::erase_if(entries, [](const Axiom::FileInfo& entry) { return entry.name.empty() || entry.name.front() == '.'; });
    std::sort(entries.begin(), entries.end(), [](const Axiom::FileInfo& a, const Axiom::FileInfo& b) {
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory;
        }
        return toLower(a.name) < toLower(b.name);
    });

    for (const auto& entry : entries) {
        const std::filesystem::path entryPath = currentPath / entry.name;
        const AssetBrowserItem::Kind kind = entry.isDirectory ? AssetBrowserItem::Kind::Folder : kindForExtension(entry.extension);

        std::shared_ptr<Axiom::TextureAsset> thumbnail;
        if (kind == AssetBrowserItem::Kind::Texture) {
            thumbnail = assetManager.getAsset<Axiom::TextureAsset>(assetManager.getUUID(entryPath));
        }

        const Axiom::UUID uuid = assetManager.getUUID(entryPath);
        const std::string displayName = entry.isDirectory ? entry.name : entryPath.stem().string();
        auto item = std::make_shared<AssetBrowserItem>(displayName, entry.extension, kind, uuid, thumbnail);

        AssetBrowserItem* rawItem = item.get();
        item->setOnClick([this, rawItem, entryPath]() {
            for (const auto& other : items) {
                other->setSelected(other.get() == rawItem);
            }
            selectedPath = entryPath;
        });
        if (entry.isDirectory) {
            item->setOnOpen([this, entryPath]() { navigateTo(entryPath); });
        } else {
            item->setOnOpen([this, rawItem, entryPath]() {
                if (!Axiom::PlatformShell::openWithDefaultApp(Axiom::FileSystem::resolvePath(entryPath))) {
                    AX_LOG_ERROR("Failed to open file {}", entryPath.generic_string());
                }
                for (const auto& other : items) {
                    other->setSelected(other.get() == rawItem);
                }
                selectedPath = entryPath;
            });
        }

        grid->addSlot(item);
        items.push_back(item);
    }

    if (entries.empty()) {
        auto hint = std::make_shared<Axiom::UIText>("This folder is empty.");
        hint->setTextColor(theme.textMuted);
        grid->addSlot(hint).setVerticalAlignment(Axiom::UIAlignment::Center);
    }
}
