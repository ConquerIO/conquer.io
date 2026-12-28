#pragma once
#include <entt/entt.hpp>

// Hace avanzar el ataque terrestre del jugador.
namespace player_attack_system {
void update(entt::registry& registry, float deltaTime);
}
