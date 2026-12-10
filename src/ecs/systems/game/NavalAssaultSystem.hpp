#pragma once
#include "ecs/components/game/Boat.hpp"
#include <entt/entt.hpp>

namespace naval_assault_system {

// El asalto nace en la celda de agua de llegada. Solo se siembran como
// candidatas las celdas conquistables vecinas de ese punto.
void start(entt::registry& registry, const Boat& boat);

void update(entt::registry& registry, float deltaTime);

} // namespace naval_assault_system
