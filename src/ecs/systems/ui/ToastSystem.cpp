#include "ecs/systems/ui/ToastSystem.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ecs/systems/ui/UiCommands.hpp"
#include <vector>

namespace toast_system {

void show(entt::registry& registry, entt::entity toast, const std::string& text, float seconds)
{
    ui::setText(registry, toast, text);
    registry.emplace_or_replace<Lifetime>(toast, seconds);
    ui::setHidden(registry, toast, false);
}

void update(entt::registry& registry, float deltaTime)
{
    std::vector<entt::entity> expired;
    for (auto [entity, life] : registry.view<Lifetime>().each()) {
        life.remaining -= deltaTime;
        if (life.remaining <= 0.0f) expired.push_back(entity);
    }
    for (entt::entity entity : expired) {
        registry.remove<Lifetime>(entity);
        ui::setHidden(registry, entity, true);
    }
}

} // namespace toast_system
