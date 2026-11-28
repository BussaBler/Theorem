#include "InspectorUI.h"

#include "Asset/UUID.h"
#include "ECS/Reflection.h"
#include "Math/Color.h"
#include "Math/Vec.h"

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

void InspectorUI::buildVec2UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto createAxis = [&](Axiom::Color color, auto getter, auto setter) {
        auto drag = std::make_shared<Axiom::UIScalarField<float>>();
        drag->setValueGetter(getter);
        drag->setValueSetter(setter);
        drag->setNormalColor(color);
        box->addSlot(drag).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
    };

    createAxis(
        Axiom::Color(0.9f, 0.1f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec2>(entity).x(); },
        componentSetter<Math::Vec2>(entity, field, [](Math::Vec2& vec, float v) { vec.x() = v; }));

    createAxis(
        Axiom::Color(0.1f, 0.9f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec2>(entity).y(); },
        componentSetter<Math::Vec2>(entity, field, [](Math::Vec2& vec, float v) { vec.y() = v; }));
}

void InspectorUI::buildVec3UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto createAxis = [&](Axiom::Color color, auto getter, auto setter) {
        auto drag = std::make_shared<Axiom::UIScalarField<float>>();
        drag->setValueGetter(getter);
        drag->setValueSetter(setter);
        drag->setNormalColor(color);
        box->addSlot(drag).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
    };

    createAxis(
        Axiom::Color(0.9f, 0.1f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec3>(entity).x(); },
        componentSetter<Math::Vec3>(entity, field, [](Math::Vec3& vec, float v) { vec.x() = v; }));

    createAxis(
        Axiom::Color(0.1f, 0.9f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec3>(entity).y(); },
        componentSetter<Math::Vec3>(entity, field, [](Math::Vec3& vec, float v) { vec.y() = v; }));

    createAxis(
        Axiom::Color(0.1f, 0.1f, 0.9f), [entity, field]() -> float { return field.get<Math::Vec3>(entity).z(); },
        componentSetter<Math::Vec3>(entity, field, [](Math::Vec3& vec, float v) { vec.z() = v; }));
}

void InspectorUI::buildVec4UI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto createAxis = [&](Axiom::Color color, auto getter, auto setter) {
        auto drag = std::make_shared<Axiom::UIScalarField<float>>();
        drag->setValueGetter(getter);
        drag->setValueSetter(setter);
        drag->setNormalColor(color);
        box->addSlot(drag).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
    };

    createAxis(
        Axiom::Color(0.9f, 0.1f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec4>(entity).x(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.x() = v; }));

    createAxis(
        Axiom::Color(0.1f, 0.9f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec4>(entity).y(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.y() = v; }));

    createAxis(
        Axiom::Color(0.1f, 0.1f, 0.9f), [entity, field]() -> float { return field.get<Math::Vec4>(entity).z(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.z() = v; }));

    createAxis(
        Axiom::Color(0.9f, 0.9f, 0.1f), [entity, field]() -> float { return field.get<Math::Vec4>(entity).w(); },
        componentSetter<Math::Vec4>(entity, field, [](Math::Vec4& vec, float v) { vec.w() = v; }));
}

void InspectorUI::buildColorUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme* theme) {
    auto colorPreview = std::make_shared<Axiom::UIButton>();

    Axiom::Color initialColor = field.get<Axiom::Color>(entity);
    colorPreview->setNormalColor(initialColor);
    colorPreview->setHoverColor(initialColor);
    colorPreview->setActiveColor(initialColor);

    box->addSlot(colorPreview).setFixedSize({theme->defaultRowHeight, theme->defaultRowHeight}).setHorizontalAlignment(Axiom::UIAlignment::Start);

    auto updatePreview = [colorPreview, entity, field]() {
        Axiom::Color c = field.get<Axiom::Color>(entity);
        colorPreview->setNormalColor(c);
        colorPreview->setHoverColor(c);
        colorPreview->setActiveColor(c);
    };

    auto createChannelSlider = [&](auto getter, auto setter) {
        auto slider = std::make_shared<Axiom::UIScalarField<float>>();
        slider->setValueGetter(getter);
        slider->setValueSetter(setter);
        slider->setNormalColor(Axiom::Color(0.5f, 0.5f, 0.5f));
        slider->setLimits(0.0f, 1.0f);
        box->addSlot(slider).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
    };

    createChannelSlider([entity, field]() -> float { return field.get<Axiom::Color>(entity).r(); },
                        [entity, field, updatePreview](float v) {
                            auto c = field.get<Axiom::Color>(entity);
                            c.r() = v;
                            field.set(entity, c);
                            updatePreview();
                        });

    createChannelSlider([entity, field]() -> float { return field.get<Axiom::Color>(entity).g(); },
                        [entity, field, updatePreview](float v) {
                            auto c = field.get<Axiom::Color>(entity);
                            c.g() = v;
                            field.set(entity, c);
                            updatePreview();
                        });

    createChannelSlider([entity, field]() -> float { return field.get<Axiom::Color>(entity).b(); },
                        [entity, field, updatePreview](float v) {
                            auto c = field.get<Axiom::Color>(entity);
                            c.b() = v;
                            field.set(entity, c);
                            updatePreview();
                        });

    createChannelSlider([entity, field]() -> float { return field.get<Axiom::Color>(entity).a(); },
                        [entity, field, updatePreview](float v) {
                            auto c = field.get<Axiom::Color>(entity);
                            c.a() = v;
                            field.set(entity, c);
                            updatePreview();
                        });
}

void InspectorUI::buildAssetHandleUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field, const Axiom::UITheme* theme,
                                     Axiom::Window& window, Axiom::AssetManager& assetManager) {
    auto slotBox = std::make_shared<Axiom::UIHorizontalBox>();

    auto getAssetName = [&assetManager, entity, field]() -> std::string {
        Axiom::UUID id = field.get<Axiom::UUID>(entity);
        if (id.isValid())
            return assetManager.getMetadata(id).name;
        return "None";
    };

    auto assetButton = std::make_shared<Axiom::UIButton>();
    assetButton->setText(getAssetName());
    assetButton->setOnClick([&window, &assetManager, self = assetButton->weak_from_this(), field, entity, getAssetName, theme]() {
        std::shared_ptr<Axiom::UIElement> button = self.lock();
        if (!button)
            return;
        Axiom::UICanvas* canvas = button->getParentCanvas();
        if (!canvas)
            return;

        Math::Vec2 modalSize(340.0f, 250.0f);

        auto modalPanel = std::make_shared<Axiom::UIPanel>();
        modalPanel->setBackgroundColor(theme->panelBackgroundColor);

        auto mainLayout = std::make_shared<Axiom::UIVerticalBox>();

        auto headerBox = std::make_shared<Axiom::UIHorizontalBox>();

        auto titleText = std::make_shared<Axiom::UIText>("Select Asset: " + field.getName());

        auto closeBtn = std::make_shared<Axiom::UIButton>();
        closeBtn->setText("X");
        closeBtn->setNormalColor(Axiom::Color(0.6f, 0.2f, 0.2f, 1.0f));
        closeBtn->setOnClick([canvas]() { canvas->closePopup(); });

        headerBox->addSlot(titleText).setAlignment(Axiom::UIAlignment::Start, Axiom::UIAlignment::Center);
        headerBox->addSlot(closeBtn)
            .setFixedSize({theme->defaultRowHeight, theme->defaultRowHeight})
            .setAlignment(Axiom::UIAlignment::End, Axiom::UIAlignment::Center);

        auto scrollBox = std::make_shared<Axiom::UIScrollBox>();

        std::vector<Axiom::UUID> assetsIds = assetManager.getAssetsByType(field.getAssetType());
        for (const auto& id : assetsIds) {
            std::string assetName = assetManager.getMetadata(id).name;
            auto itemBtn = std::make_shared<Axiom::UIButton>();
            itemBtn->setText(assetName);
            itemBtn->setOnClick([entity, id, field, self, getAssetName, canvas]() {
                field.set(entity, id);
                if (auto button = std::static_pointer_cast<Axiom::UIButton>(self.lock())) {
                    button->setText(getAssetName());
                }
                canvas->closePopup();
            });

            scrollBox->addSlot(itemBtn).setHorizontalAlignment(Axiom::UIAlignment::Fill).setMargin({2.0f, 2.0f, 2.0f, 2.0f});
        }

        mainLayout->addSlot(headerBox).setMargin(theme->containerPadding).setHorizontalAlignment(Axiom::UIAlignment::Fill);
        mainLayout->addSlot(scrollBox).setAlignment(Axiom::UIAlignment::Fill, Axiom::UIAlignment::Fill);

        modalPanel->addSlot(mainLayout).setAlignment(Axiom::UIAlignment::Fill, Axiom::UIAlignment::Fill);

        Math::Vec2 screenSize = Math::Vec2(window.getWidth(), window.getHeight());
        Math::Vec2 modalPos = (screenSize - modalSize) * 0.5f;

        canvas->openPopup(modalPanel, modalPos);
    });

    auto clearButton = std::make_shared<Axiom::UIButton>();
    clearButton->setText("X");
    clearButton->setNormalColor(Axiom::Color::red());
    clearButton->setOnClick([entity, field, assetButton, getAssetName]() {
        field.set(entity, Axiom::UUID());
        assetButton->setText(getAssetName());
    });

    slotBox->addSlot(assetButton).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f).setMargin({0.0f, 0.0f, 4.0f, 0.0f});
    slotBox->addSlot(clearButton).setFixedSize({theme->defaultRowHeight, theme->defaultRowHeight});
    box->addSlot(slotBox).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
}

void InspectorUI::buildEnumUI(std::shared_ptr<Axiom::UIHorizontalBox> box, Axiom::Entity entity, const Axiom::Field& field) {
    auto dropdown = std::make_shared<Axiom::UIDropdown>();
    dropdown->setOptions(field.getEnumOptions());

    dropdown->setOptions(field.getEnumOptions())
        .setValueGetter([entity, field]() -> int { return field.get<Axiom::EnumValue>(entity).value; })
        .setValueSetter([entity, field](int index) { field.set(entity, Axiom::EnumValue{.value = index}); });

    box->addSlot(dropdown).setHorizontalAlignment(Axiom::UIAlignment::Fill).setFill(1.0f);
}
