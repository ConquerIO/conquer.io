#pragma once
#include <entt/entt.hpp>

// Ticks de crecimiento de tropas (y desgaste de los barcos) cada TICK_INTERVAL.
namespace troop_growth_system {
void update(entt::registry& registry, float deltaTime);
}
