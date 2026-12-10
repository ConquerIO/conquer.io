#include "ecs/systems/ui/UiInputSystem.hpp"
#include "ecs/components/ui/Interaction.hpp"
#include "ecs/components/ui/Tags.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ecs/systems/ui/UiCommands.hpp"
#include "services/AudioManager.hpp"
#include <algorithm>

namespace ui_input_system {

void updateHover(entt::registry& registry, Vector2 mouse)
{
    std::vector<entt::entity> entered;
    std::vector<entt::entity> left;

    for (auto [entity, rect] : registry.view<const Clickable, const UiRect>().each()) {
        const bool interactive = registry.all_of<Visible>(entity)
            && !registry.any_of<Hidden, Disabled>(entity);
        const bool inside = interactive && CheckCollisionPointRec(mouse, rect.bounds);
        const bool wasHovered = registry.all_of<Hovered>(entity);

        if (inside && !wasHovered) entered.push_back(entity);
        if (!inside && wasHovered) left.push_back(entity);
    }

    for (entt::entity entity : left) registry.remove<Hovered>(entity);
    for (entt::entity entity : entered) {
        registry.emplace<Hovered>(entity);
        // Solo suena al entrar en el botón, no cada frame
        if (registry.all_of<UiSound>(entity)) AudioManager::play(Sfx::UiHover);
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

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (auto [entity, widgetScreen, rect] : registry.view<const UiScreen, const UiRect>().each()) {
            if (!inScreen(entity) || !CheckCollisionPointRec(mouse, rect.bounds)) continue;

            const bool blocks = registry.any_of<Clickable, BlocksInput>(entity);
            if (blocks) result.consumed = true;

            if (registry.all_of<Clickable, OnClick>(entity) && !registry.all_of<Disabled>(entity)) {
                result.actions.push_back(registry.get<OnClick>(entity).action);
                if (registry.all_of<UiSound>(entity)) AudioManager::play(Sfx::UiClick);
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

} // namespace ui_input_system
