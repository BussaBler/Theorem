#include "InspectorUI.h"

#include "Asset/UUID.h"
#include "ECS/Reflection.h"
#include "Math/Color.h"
#include "Math/Vec.h"
#include "UI/UIDropZone.h"
#include "UI/UIElement.h"

#include <algorithm>
#include <any>
#include <functional>
#include <memory>
#include <string>

template <typename T, typename Modify> std::function<void(float)> componentSetter(Axiom::Entity entity, const Axiom::Field& field, Modify modify) {
    return [entity, field, modify](float v) {
        T value = field.get<T>(entity);
        modify(value, v);
        field.set(entity, value);
    };
}

std::shared_ptr<Axiom::UIElement> InspectorUI::createFieldUI(Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme* theme,
                                                             Axiom::Window& window, Axiom::AssetManager& assetManager) {
    auto horizontalBox = std::make_shared<Axiom::UIHorizontalBox>();

    std::string displayName = "";
    for (size_t i = 0; i < field.getName().size(); i++) {
        if (i == 0) {
            displayName += std::toupper(field.getName()[i]);
        } else if (std::isupper(field.getName()[i])) {
            displayName += " ";
            displayName += field.getName()[i];
        } else {
            displayName += field.getName()[i];
        }
    }

    auto label = std::make_shared<Axiom::UIText>(displayName);
    label->setTextColor(theme->textMuted);
    horizontalBox->addSlot(label).setFixedSize({120.0f, -1.0f}).setVerticalAlignment(Axiom::UIAlignment::Center);

    switch (field.getType()) {
    case Axiom::FieldType::Float:
        buildFloatUI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::Int:
        buildIntUI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::Bool:
        buildBoolUI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::String:
        buildStringUI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::Vec2:
        buildVec2UI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::Vec3:
        buildVec3UI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::Vec4:
        buildVec4UI(horizontalBox, entity, field);
        break;
    case Axiom::FieldType::Color:
        buildColorUI(horizontalBox, entity, field, theme);
        break;
    case Axiom::FieldType::AssetHandle:
        buildAssetHandleUI(horizontalBox, entity, field, theme, window, assetManager);
        break;
    case Axiom::FieldType::Enum:
        buildEnumUI(horizontalBox, entity, field);
        break;
    default:
        break;
    }

    return horizontalBox;
}

void InspectorUI::buildFloatUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto drag = std::make_shared<Axiom::UIScalarField<float>>();
    drag->setValueGetter([entity, field]() -> float { return field.get<float>(entity); });
    drag->setValueSetter([entity, field](float newValue) { field.set(entity, newValue); });
    box->addSlot(drag).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
}

void InspectorUI::buildIntUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto drag = std::make_shared<Axiom::UIScalarField<int>>();
    drag->setValueGetter([entity, field] -> int { return field.get<int>(entity); });
    drag->setValueSetter([entity, field](int newValue) { field.set(entity, newValue); });
    box->addSlot(drag).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
}

void InspectorUI::buildBoolUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto checkBox = std::make_shared<Axiom::UICheckbox>();
    checkBox->setValueGetter([entity, field]() -> bool { return field.get<bool>(entity); });
    checkBox->setValueSetter([entity, field](bool newValue) { field.set(entity, newValue); });
    box->addSlot(checkBox).setHorizontalAlignment(Axiom::UIAlignment::Start);
}

void InspectorUI::buildStringUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto textInput = std::make_shared<Axiom::UITextInput>();
    textInput->setValueGetter([entity, field]() -> std::string { return field.get<std::string>(entity); });
    textInput->setValueSetter([entity, field](const std::string& newValue) { field.set(entity, newValue); });
    box->addSlot(textInput).setFill(1.0f);
}

namespace {
    const Axiom::Color AXIS_X(0.86f, 0.38f, 0.38f);
    const Axiom::Color AXIS_Y(0.47f, 0.78f, 0.45f);
    const Axiom::Color AXIS_Z(0.42f, 0.58f, 0.92f);
    const Axiom::Color AXIS_W(0.86f, 0.78f, 0.40f);

    template <typename Getter, typename Setter>
    std::shared_ptr<Axiom::UIScalarField<float>> addAxisField(const std::shared_ptr<Axiom::UIHorizontalBox>& box, const char* axis, const Axiom::Color& color,
                                                              Getter getter, Setter setter, bool isLast) {
        auto label = std::make_shared<Axiom::UIText>(axis);
        label->setTextColor(color);
        box->addSlot(label).setMargin({0.0f, 0.0f, 3.0f, 0.0f}).setVerticalAlignment(Axiom::UIAlignment::Center);

        auto drag = std::make_shared<Axiom::UIScalarField<float>>();
        drag->setValueGetter(getter);
        drag->setValueSetter(setter);
        box->addSlot(drag)
            .setMargin({0.0f, 0.0f, isLast ? 0.0f : 6.0f, 0.0f})
            .setHorizontalAlignment(Axiom::UIAlignment::Fill)
            .setVerticalAlignment(Axiom::UIAlignment::Center)
            .setFill(1.0f);
        return drag;
    }
} // namespace

void InspectorUI::buildVec2UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    addAxisField(
        box, "X", AXIS_X, [entity, field]() -> float { return field.get<Math::Vec2>(entity).x(); },
        componentSetter<Math::Vec2>(entity, field, [](Math::Vec2& vec, float v) { vec.x() = v; }), false);
    addAxisField(
        box, "Y", AXIS_Y, [entity, field]() -> float { return field.get<Math::Vec2>(entity).y(); },
        componentSetter<Math::Vec2>(entity, field, [](Math::Vec2& vec, float v) { vec.y() = v; }), true);
}

void InspectorUI::buildVec3UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    addAxisField(
        box, "X", AXIS_X, [entity, field]() -> float { return field.get<Math::Vec3>(entity).x(); },
        componentSetter<Math::Vec3>(entity, field, [](Math::Vec3& vec, float v) { vec.x() = v; }), false);
    addAxisField(
        box, "Y", AXIS_Y, [entity, field]() -> float { return field.get<Math::Vec3>(entity).y(); },
        componentSetter<Math::Vec3>(entity, field, [](Math::Vec3& vec, float v) { vec.y() = v; }), false);
    addAxisField(
        box, "Z", AXIS_Z, [entity, field]() -> float { return field.get<Math::Vec3>(entity).z(); },
        componentSetter<Math::Vec3>(entity, field, [](Math::Vec3& vec, float v) { vec.z() = v; }), true);
}

void InspectorUI::buildVec4UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    addAxisField(
        box, "X", AXIS_X, [entity, field]() -> float { return field.get<Math::Vec4>(entity).x(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.x() = v; }), false);
    addAxisField(
        box, "Y", AXIS_Y, [entity, field]() -> float { return field.get<Math::Vec4>(entity).y(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.y() = v; }), false);
    addAxisField(
        box, "Z", AXIS_Z, [entity, field]() -> float { return field.get<Math::Vec4>(entity).z(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.z() = v; }), false);
    addAxisField(
        box, "W", AXIS_W, [entity, field]() -> float { return field.get<Math::Vec4>(entity).w(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.w() = v; }), true);
}

void InspectorUI::buildColorUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme* theme) {
    auto colorPreview = std::make_shared<Axiom::UIButton>();
    const Axiom::Color initialColor = field.get<Axiom::Color>(entity);
    colorPreview->setNormalColor(initialColor).setHoverColor(initialColor).setActiveColor(initialColor);
    box->addSlot(colorPreview)
        .setFixedSize({theme->defaultRowHeight, theme->defaultRowHeight - 4.0f})
        .setMargin({0.0f, 0.0f, 8.0f, 0.0f})
        .setVerticalAlignment(Axiom::UIAlignment::Center);

    auto updatePreview = [colorPreview, entity, field]() {
        const Axiom::Color c = field.get<Axiom::Color>(entity);
        colorPreview->setNormalColor(c).setHoverColor(c).setActiveColor(c);
    };

    auto channelSetter = [entity, field, updatePreview](auto modify) {
        return [entity, field, updatePreview, modify](float v) {
            Axiom::Color c = field.get<Axiom::Color>(entity);
            modify(c, v);
            field.set(entity, c);
            updatePreview();
        };
    };

    addAxisField(
        box, "R", AXIS_X, [entity, field]() -> float { return field.get<Axiom::Color>(entity).r(); },
        channelSetter([](Axiom::Color& c, float v) { c.r() = v; }), false)
        ->setLimits(0.0f, 1.0f);
    addAxisField(
        box, "G", AXIS_Y, [entity, field]() -> float { return field.get<Axiom::Color>(entity).g(); },
        channelSetter([](Axiom::Color& c, float v) { c.g() = v; }), false)
        ->setLimits(0.0f, 1.0f);
    addAxisField(
        box, "B", AXIS_Z, [entity, field]() -> float { return field.get<Axiom::Color>(entity).b(); },
        channelSetter([](Axiom::Color& c, float v) { c.b() = v; }), false)
        ->setLimits(0.0f, 1.0f);
    addAxisField(
        box, "A", theme->textMuted, [entity, field]() -> float { return field.get<Axiom::Color>(entity).a(); },
        channelSetter([](Axiom::Color& c, float v) { c.a() = v; }), true)
        ->setLimits(0.0f, 1.0f);
}

namespace {
    std::shared_ptr<Axiom::UIButton> makeFlatButton(const std::string& text, const Axiom::UITheme* theme, const Axiom::Color& normal) {
        auto button = std::make_shared<Axiom::UIButton>();
        button->setText(text);
        button->setTextAlignment(Axiom::UIAlignment::Start);
        button->setNormalColor(normal);
        return button;
    }

    std::shared_ptr<Axiom::UIButton> makeClearButton(const Axiom::UITheme* theme) {
        auto button = std::make_shared<Axiom::UIButton>();
        button->setText("x");
        button->setTextColor(theme->textMuted);
        button->setNormalColor(theme->controlNormalColor);
        button->setHoverColor(Axiom::Color(0.70f, 0.20f, 0.24f));
        button->setActiveColor(Axiom::Color(0.55f, 0.14f, 0.18f));
        return button;
    }
} // namespace

void InspectorUI::buildAssetHandleUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme* theme,
                                     Axiom::Window& window, Axiom::AssetManager& assetManager) {
    auto slotBox = std::make_shared<Axiom::UIHorizontalBox>();

    auto assetButton = makeFlatButton("", theme, theme->controlNormalColor);
    auto refreshButton = [&assetManager, entity, field, theme](Axiom::UIButton& button) {
        const Axiom::UUID id = field.get<Axiom::UUID>(entity);
        const bool hasAsset = id.isValid() && assetManager.isAssetRegistered(id);
        button.setText(hasAsset ? assetManager.getMetadata(id).name : std::string("None"));
        button.setTextColor(hasAsset ? theme->textPrimary : theme->textMuted);
    };
    refreshButton(*assetButton);

    assetButton->setOnClick([&window, &assetManager, self = std::weak_ptr<Axiom::UIButton>(assetButton), field, entity, theme, refreshButton]() {
        std::shared_ptr<Axiom::UIButton> button = self.lock();
        if (!button) {
            return;
        }
        Axiom::UICanvas* canvas = button->getParentCanvas();
        if (!canvas) {
            return;
        }

        const Math::Vec2 modalSize(360.0f, 300.0f);
        const Axiom::UUID current = field.get<Axiom::UUID>(entity);

        auto modalPanel = std::make_shared<Axiom::UIPanel>();
        modalPanel->setBackgroundColor(theme->panelBackgroundColor);
        modalPanel->setPadding(theme->containerPadding);

        auto mainLayout = std::make_shared<Axiom::UIVerticalBox>();
        modalPanel->addSlot(mainLayout).setAlignment(Axiom::UIAlignment::Fill, Axiom::UIAlignment::Fill);

        auto header = std::make_shared<Axiom::UIPanel>();
        header->setBackgroundColor(theme->headerBackgroundColor);
        header->setPadding(UIEdgeInsets(theme->panelPadding.left, 0.0f, 3.0f, 0.0f));
        auto headerRow = std::make_shared<Axiom::UIHorizontalBox>();
        header->addSlot(headerRow).setAlignment(Axiom::UIAlignment::Fill, Axiom::UIAlignment::Fill);

        auto titleText = std::make_shared<Axiom::UIText>("Select " + field.getName());
        titleText->setTextColor(theme->textMuted);
        titleText->setTruncate(true);
        headerRow->addSlot(titleText).setFill(1.0f).setAlignment(Axiom::UIAlignment::Start, Axiom::UIAlignment::Center);

        auto closeButton = makeClearButton(theme);
        closeButton->setNormalColor(theme->headerBackgroundColor);
        closeButton->setOnClick([canvas]() { canvas->closePopup(); });
        const float closeSize = theme->headerRowHeight - 6.0f;
        headerRow->addSlot(closeButton).setFixedSize({closeSize, closeSize}).setVerticalAlignment(Axiom::UIAlignment::Center);

        mainLayout->addSlot(header)
            .setFixedSize({-1.0f, theme->headerRowHeight})
            .setMargin({0.0f, 0.0f, 0.0f, 4.0f})
            .setHorizontalAlignment(Axiom::UIAlignment::Fill);

        auto scrollBox = std::make_shared<Axiom::UIScrollBox>();
        mainLayout->addSlot(scrollBox).setFill(1.0f).setAlignment(Axiom::UIAlignment::Fill, Axiom::UIAlignment::Fill);

        auto addOption = [&](const std::string& name, Axiom::UUID uuid, bool muted) {
            const bool isCurrent = uuid == current;
            auto option = makeFlatButton(name, theme, isCurrent ? theme->accentColor : theme->panelBackgroundColor);
            if (isCurrent) {
                option->setHoverColor(theme->accentHoverColor);
            } else if (muted) {
                option->setTextColor(theme->textMuted);
            }
            option->setOnClick([entity, uuid, field, self, canvas, refreshButton]() {
                field.set(entity, uuid);
                if (auto button = self.lock()) {
                    refreshButton(*button);
                }
                canvas->closePopup();
            });
            scrollBox->addSlot(option)
                .setFixedSize({-1.0f, theme->defaultRowHeight})
                .setMargin({0.0f, 0.0f, 0.0f, 2.0f})
                .setHorizontalAlignment(Axiom::UIAlignment::Fill);
        };

        addOption("None", Axiom::UUID(), true);

        std::vector<Axiom::UUID> assetIds = assetManager.getAssetsByType(field.getAssetType());
        std::erase_if(assetIds, [&assetManager](Axiom::UUID id) { return !id.isValid() || assetManager.getMetadata(id).filePath.empty(); });
        std::sort(assetIds.begin(), assetIds.end(),
                  [&assetManager](Axiom::UUID a, Axiom::UUID b) { return assetManager.getMetadata(a).name < assetManager.getMetadata(b).name; });
        for (const Axiom::UUID uuid : assetIds) {
            addOption(assetManager.getMetadata(uuid).name, uuid, false);
        }
        if (assetIds.empty()) {
            auto hint = std::make_shared<Axiom::UIText>("No assets of this type in the project.");
            hint->setTextColor(theme->textMuted);
            scrollBox->addSlot(hint).setFixedSize({-1.0f, theme->defaultRowHeight}).setMargin({theme->panelPadding.left, 4.0f, 0.0f, 0.0f});
        }

        const Math::Vec2 screenSize(window.getWidth(), window.getHeight());
        canvas->openPopup(modalPanel, (screenSize - modalSize) * 0.5f);
    });

    auto clearButton = makeClearButton(theme);
    clearButton->setOnClick([entity, field, self = std::weak_ptr<Axiom::UIButton>(assetButton), refreshButton]() {
        field.set(entity, Axiom::UUID());
        if (auto button = self.lock()) {
            refreshButton(*button);
        }
    });

    auto dropZone = std::make_shared<Axiom::UIDropZone>(
        assetButton,
        [&assetManager, expectedType = field.getAssetType()](const Axiom::UIElement::DragPayload& payload) {
            if (payload.type != Axiom::UIElement::DragPayloadType::Asset) {
                return false;
            }
            const auto* assetUuid = std::any_cast<Axiom::UUID>(&payload.data);
            return assetUuid && assetUuid->isValid() && (expectedType == Axiom::AssetType::None || assetManager.getMetadata(*assetUuid).type == expectedType);
        },
        [entity, field, self = std::weak_ptr<Axiom::UIButton>(assetButton), refreshButton](const Axiom::UIElement::DragPayload& payload) {
            const auto* assetUuid = std::any_cast<Axiom::UUID>(&payload.data);
            if (!assetUuid) {
                return false;
            }
            field.set(entity, *assetUuid);
            if (auto button = self.lock()) {
                refreshButton(*button);
            }
            return true;
        });

    slotBox->addSlot(dropZone).setFill(1.0f).setVerticalAlignment(Axiom::UIAlignment::Center);
    slotBox->addSlot(clearButton)
        .setFixedSize({theme->defaultRowHeight, theme->defaultRowHeight})
        .setMargin({4.0f, 0.0f, 0.0f, 0.0f})
        .setVerticalAlignment(Axiom::UIAlignment::Center);
    box->addSlot(slotBox).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
}

void InspectorUI::buildEnumUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto dropdown = std::make_shared<Axiom::UIDropdown>();
    dropdown->setOptions(field.getEnumOptions())
        .setValueGetter([entity, field]() -> int { return field.get<Axiom::EnumValue>(entity).value; })
        .setValueSetter([entity, field](int index) { field.set(entity, Axiom::EnumValue{.value = index}); });

    box->addSlot(dropdown).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
}
