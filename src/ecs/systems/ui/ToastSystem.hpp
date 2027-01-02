#pragma once
#include <entt/entt.hpp>
#include <string>

namespace toast_system {

// Muestra `text` en el widget de aviso durante `seconds` segundos.
void show(entt::registry& registry, entt::entity toast, const std::string& text, float seconds = 3.0f);

// Consume el tiempo de vida de los avisos y oculta los que se agotan.
void update(entt::registry& registry, float deltaTime);

} // namespace toast_system
