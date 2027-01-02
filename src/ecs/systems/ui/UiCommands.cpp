#include "ecs/systems/ui/UiCommands.hpp"
#include "ecs/components/ui/Interaction.hpp"
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"

namespace ui {

void showScreen(entt::registry& registry, int screen, bool visible)
{
    for (auto [entity, widgetScreen] : registry.view<const UiScreen>().each()) {
        if (widgetScreen.id != screen) continue;
        if (visible) registry.emplace_or_replace<Visible>(entity);
        else registry.remove<Visible, Hovered>(entity);
        // Al mostrar u ocultar la pantalla, los desplegables vuelven a cerrarse.
        if (UiDropdown* dropdown = registry.try_get<UiDropdown>(entity)) {
            dropdown->open = false;
            dropdown->highlighted = -1;
        }
    }
}

bool isScreenVisible(const entt::registry& registry, int screen)
{
    for (auto [entity, widgetScreen] : registry.view<const UiScreen, const Visible>().each()) {
        if (widgetScreen.id == screen) return true;
    }
    return false;
}

void setHidden(entt::registry& registry, entt::entity widget, bool hidden)
{
    if (hidden) {
        registry.emplace_or_replace<Hidden>(widget);
        registry.remove<Hovered>(widget);
    } else {
        registry.remove<Hidden>(widget);
    }
}

void setEnabled(entt::registry& registry, entt::entity widget, bool enabled)
{
    if (enabled) {
        registry.remove<Disabled>(widget);
    } else {
        registry.emplace_or_replace<Disabled>(widget);
        registry.remove<Hovered>(widget);
    }
}

void setText(entt::registry& registry, entt::entity widget, const std::string& text)
{
    if (auto* label = registry.try_get<UiLabel>(widget)) { label->text = text; label->locKey = nullptr; }
    if (auto* button = registry.try_get<ThemedButton>(widget)) { button->label = text; button->locKey = nullptr; }
    if (auto* button = registry.try_get<ColorButton>(widget)) { button->label = text; button->locKey = nullptr; }
    if (auto* item = registry.try_get<MenuItem>(widget)) { item->label = text; item->locKey = nullptr; }
}

void select(entt::registry& registry, entt::entity widget)
{
    const int screen = registry.get<UiScreen>(widget).id;
    for (auto [entity, widgetScreen, selectable] : registry.view<const UiScreen, const Selectable>().each()) {
        if (widgetScreen.id == screen) registry.remove<Selected>(entity);
    }
    registry.emplace_or_replace<Selected>(widget);
}

std::size_t stepperValue(const UiStepper& stepper)
{
    if (stepper.value.empty()) return stepper.defaultValue;
    try {
        return std::stoul(stepper.value);
    } catch (...) {
        return stepper.defaultValue;
    }
}

void normalizeStepper(UiStepper& stepper)
{
    if (stepper.value.empty()) {
        stepper.value = std::to_string(stepper.defaultValue);
        return;
    }

    std::size_t value = stepperValue(stepper);
    if (value < stepper.minValue) value = stepper.minValue;
    if (value > stepper.maxValue) value = stepper.maxValue;
    stepper.value = std::to_string(value);
}

} // namespace ui
