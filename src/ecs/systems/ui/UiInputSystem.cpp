#include "ecs/systems/ui/UiInputSystem.hpp"
#include "ecs/components/ui/Interaction.hpp"
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ecs/systems/ui/UiCommands.hpp"
#include "services/AudioManager.hpp"
#include "ui/UiDraw.hpp"
#include <algorithm>

namespace ui_input_system {

void updateHover(entt::registry& registry, Vector2 mouse, int onlyScreen)
{
    std::vector<entt::entity> entered;
    std::vector<entt::entity> left;

    for (auto [entity, rect] : registry.view<const Clickable, const UiRect>().each()) {
        const bool interactive = registry.all_of<Visible>(entity)
            && !registry.any_of<Hidden, Disabled>(entity)
            && (onlyScreen == 0 || registry.get<UiScreen>(entity).id == onlyScreen);
        const bool inside = interactive && CheckCollisionPointRec(mouse, rect.bounds);
        const bool wasHovered = registry.all_of<Hovered>(entity);

        if (inside && !wasHovered) entered.push_back(entity);
        if (!inside && wasHovered) left.push_back(entity);
    }

    for (entt::entity entity : left) registry.remove<Hovered>(entity);
    for (entt::entity entity : entered) {
        registry.emplace<Hovered>(entity);
        // Solo suena al entrar en el botón, no cada frame
        if (const UiSound* sound = registry.try_get<UiSound>(entity); sound && sound->hover) AudioManager::play(Sfx::UiHover);
    }
}

Result processScreen(entt::registry& registry, int screen, Vector2 mouse, bool keyboardNav)
{
    Result result;

    auto inScreen = [&](entt::entity entity) {
        return registry.get<UiScreen>(entity).id == screen
            && registry.all_of<Visible>(entity)
            && !registry.all_of<Hidden>(entity);
    };

    // Resalta la opción bajo el ratón cuando un desplegable está abierto.
    for (auto [entity, dropdown] : registry.view<UiDropdown>().each()) {
        if (!inScreen(entity) || !dropdown.open) continue;
        const Rectangle box = registry.get<UiRect>(entity).bounds;
        dropdown.highlighted = -1;
        for (int i = 0; i < static_cast<int>(dropdown.options.size()); ++i) {
            if (CheckCollisionPointRec(mouse, UiDraw::dropdownOptionRect(box, i))) {
                dropdown.highlighted = i;
                break;
            }
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        // Con un desplegable abierto, el clic solo elige opción, lo cierra o lo pliega;
        // nunca llega a los widgets que haya debajo.
        entt::entity openDropdown = entt::null;
        for (auto [entity, dropdown] : registry.view<UiDropdown>().each()) {
            if (inScreen(entity) && dropdown.open) { openDropdown = entity; break; }
        }
        if (openDropdown != entt::null) {
            UiDropdown& dropdown = registry.get<UiDropdown>(openDropdown);
            const Rectangle box = registry.get<UiRect>(openDropdown).bounds;
            result.consumed = true;
            int option = -1;
            if (!CheckCollisionPointRec(mouse, box)) {
                for (int i = 0; i < static_cast<int>(dropdown.options.size()); ++i) {
                    if (CheckCollisionPointRec(mouse, UiDraw::dropdownOptionRect(box, i))) {
                        option = i;
                        break;
                    }
                }
            }
            if (option >= 0) {
                const bool changed = option != dropdown.selected;
                dropdown.selected = option;
                dropdown.open = false;
                dropdown.highlighted = -1;
                AudioManager::play(Sfx::UiChange);
                if (changed) result.actions.push_back(dropdown.actionBase + option);
            } else {
                dropdown.open = false;
                dropdown.highlighted = -1;
                if (const UiSound* sound = registry.try_get<UiSound>(openDropdown)) AudioManager::play(sound->click);
            }
            return result;
        }

        // Ningún desplegable abierto: pulsar una caja cerrada la despliega.
        for (auto [entity, dropdown] : registry.view<UiDropdown>().each()) {
            if (!inScreen(entity) || registry.all_of<Disabled>(entity)) continue;
            if (!CheckCollisionPointRec(mouse, registry.get<UiRect>(entity).bounds)) continue;
            dropdown.open = true;
            dropdown.highlighted = dropdown.selected;
            result.consumed = true;
            if (const UiSound* sound = registry.try_get<UiSound>(entity)) AudioManager::play(sound->click);
            return result;
        }

        for (auto [entity, widgetScreen, rect] : registry.view<const UiScreen, const UiRect>().each()) {
            if (!inScreen(entity) || !CheckCollisionPointRec(mouse, rect.bounds)) continue;

            const bool blocks = registry.any_of<Clickable, BlocksInput>(entity);
            if (blocks) result.consumed = true;

            if (registry.all_of<Clickable, OnClick>(entity) && !registry.all_of<Disabled>(entity)) {
                result.actions.push_back(registry.get<OnClick>(entity).action);
                if (const UiSound* sound = registry.try_get<UiSound>(entity)) AudioManager::play(sound->click);
            }
        }
    }

    if (!keyboardNav) return result;

    // Navegación con teclado: Tab/arriba/abajo alternan, izquierda/derecha van a los extremos.
    std::vector<entt::entity> options;
    for (auto [entity, selectable] : registry.view<const Selectable>().each()) {
        if (inScreen(entity) && !registry.all_of<Disabled>(entity)) options.push_back(entity);
    }
    if (options.empty()) return result;

    std::sort(options.begin(), options.end(), [&registry](entt::entity a, entt::entity b) {
        return registry.get<Selectable>(a).order < registry.get<Selectable>(b).order;
    });

    auto current = std::find_if(options.begin(), options.end(),
                                [&registry](entt::entity e) { return registry.all_of<Selected>(e); });
    std::size_t index = current == options.end() ? 0 : static_cast<std::size_t>(current - options.begin());

    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_DOWN)) index = (index + 1) % options.size();
    if (IsKeyPressed(KEY_UP)) index = (index + options.size() - 1) % options.size();
    if (IsKeyPressed(KEY_LEFT)) index = 0;
    if (IsKeyPressed(KEY_RIGHT)) index = options.size() - 1;

    // El ratón también mueve la selección para que ambos métodos convivan.
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (registry.all_of<Hovered>(options[i])) index = i;
    }

    ui::select(registry, options[index]);

    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && registry.all_of<OnClick>(options[index])) {
        result.actions.push_back(registry.get<OnClick>(options[index]).action);
    }

    return result;
}

namespace {
bool activeIn(const entt::registry& registry, entt::entity entity, int screen)
{
    return registry.all_of<UiScreen, Visible>(entity)
        && registry.get<UiScreen>(entity).id == screen
        && !registry.any_of<Hidden, Disabled>(entity);
}

// Zona del widget que recibe el foco (en los contadores, solo el campo central).
Rectangle focusArea(const entt::registry& registry, entt::entity entity)
{
    const Rectangle bounds = registry.get<UiRect>(entity).bounds;
    return registry.all_of<UiStepper>(entity) ? UiDraw::stepperField(bounds) : bounds;
}
}

bool updateFocus(entt::registry& registry, int screen, Vector2 mouse)
{
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return false;

    entt::entity hit = entt::null;
    for (auto [entity, rect] : registry.view<const Focusable, const UiRect>().each()) {
        if (activeIn(registry, entity, screen) && CheckCollisionPointRec(mouse, focusArea(registry, entity))) {
            hit = entity;
        }
    }

    for (auto [entity, widgetScreen] : registry.view<const Focusable, const UiScreen>().each()) {
        if (widgetScreen.id == screen && entity != hit) registry.remove<Focused>(entity);
    }
    if (hit != entt::null) registry.emplace_or_replace<Focused>(hit);
    return hit != entt::null;
}

void updateTextInput(entt::registry& registry, float deltaTime)
{
    for (auto [entity, field] : registry.view<UiTextField>().each()) {
        if (!registry.all_of<Focused>(entity)) {
            field.backspaceTimer = 0.0f;
            field.backspaceRepeating = false;
            continue;
        }

        int key = GetCharPressed(); // entrada de texto para el nombre del jugador
        while (key > 0) {
            if (key >= 32 && key <= 125 && field.text.size() < field.maxLength) {
                field.text.push_back(static_cast<char>(key));
                AudioManager::play(Sfx::UiType);
            }
            key = GetCharPressed();
        }

        // Borrado: una pulsación borra una letra; mantenida, repite tras una espera
        if (IsKeyDown(KEY_BACKSPACE) && !field.text.empty()) {
            if (IsKeyPressed(KEY_BACKSPACE)) {
                field.text.pop_back();
                AudioManager::play(Sfx::UiType);
                field.backspaceTimer = 0.0f;
                field.backspaceRepeating = false;
            } else {
                field.backspaceTimer += deltaTime;
                if (!field.backspaceRepeating && field.backspaceTimer >= 0.4f) {
                    field.backspaceRepeating = true;
                    field.backspaceTimer = 0.0f;
                    if (!field.text.empty()) field.text.pop_back();
                } else if (field.backspaceRepeating && field.backspaceTimer >= 0.05f) {
                    field.backspaceTimer = 0.0f;
                    if (!field.text.empty()) field.text.pop_back();
                }
            }
        } else {
            field.backspaceTimer = 0.0f;
            field.backspaceRepeating = false;
        }

        field.cursorTimer += deltaTime;
    }

    for (auto [entity, stepper] : registry.view<UiStepper, const Focused>().each()) {
        int key = GetCharPressed();
        while (key > 0) {
            if (key >= '0' && key <= '9' && stepper.value.size() < stepper.maxDigits) {
                stepper.value.push_back(static_cast<char>(key));
                AudioManager::play(Sfx::UiType);
            }
            key = GetCharPressed();
        }

        if (IsKeyPressed(KEY_BACKSPACE) && !stepper.value.empty()) {
            stepper.value.pop_back();
            AudioManager::play(Sfx::UiType);
        }
    }
}

bool updateSliders(entt::registry& registry, int screen, Vector2 mouse)
{
    bool changed = false;

    for (auto [entity, slider, rect] : registry.view<UiSlider, const UiRect>().each()) {
        if (!activeIn(registry, entity, screen)) continue;
        const Rectangle bounds = rect.bounds;
        if (bounds.width <= 0.0f) continue;

        // La zona de agarre es algo más alta que la barra
        const float pad = bounds.height * 0.5f;
        const Rectangle hit{bounds.x, bounds.y - pad, bounds.width, bounds.height + pad * 2.0f};

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, hit)) {
            slider.dragging = true;
        }

        if (slider.dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            const float next = std::clamp((mouse.x - bounds.x) / bounds.width, 0.0f, 1.0f);
            if (next != slider.value) {
                slider.value = next;
                changed = true;
            }
        }

        if (slider.dragging && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            slider.dragging = false;
            AudioManager::play(Sfx::UiChange);
        }
    }

    return changed;
}

void updateSteppers(entt::registry& registry, int screen, Vector2 mouse)
{
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;

    for (auto [entity, stepper, rect] : registry.view<UiStepper, const UiRect>().each()) {
        if (!activeIn(registry, entity, screen)) continue;

        const bool minus = CheckCollisionPointRec(mouse, UiDraw::stepperMinus(rect.bounds));
        const bool plus = CheckCollisionPointRec(mouse, UiDraw::stepperPlus(rect.bounds));
        if (!minus && !plus) continue;

        AudioManager::play(Sfx::UiChange);
        std::size_t value = ui::stepperValue(stepper);
        if (minus) value = (value <= stepper.minValue + stepper.step) ? stepper.minValue : value - stepper.step;
        if (plus) value = std::min(stepper.maxValue, value + stepper.step);
        stepper.value = std::to_string(value);
    }
}

} // namespace ui_input_system
