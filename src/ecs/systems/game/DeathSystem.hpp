#pragma once
#include <entt/entt.hpp>

// Detecta la derrota del jugador y elimina los bots sin territorio.
namespace death_system {
void update(entt::registry& registry);
}
