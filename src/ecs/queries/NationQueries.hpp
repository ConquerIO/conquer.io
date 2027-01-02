#pragma once
#include "ecs/components/game/Target.hpp"
#include "world/Map.hpp"
#include <entt/entt.hpp>
#include <cstddef>
#include <vector>

// Consultas de solo lectura sobre las naciones de la partida.
namespace nation {

// Naciones vivas ordenadas por NationIndex (jugador primero).
std::vector<entt::entity> ordered(const entt::registry& registry);

// Nación del jugador humano.
entt::entity player(const entt::registry& registry);

// true si la entidad es una nación que sigue en la partida.
bool alive(const entt::registry& registry, entt::entity entity);

std::size_t cellCount(const entt::registry& registry, entt::entity entity);
std::size_t troops(const entt::registry& registry, entt::entity entity);

float calculateTroopLimit(float pixels);
float calculateInterest(float troops, float pixels);
float interest(const entt::registry& registry, entt::entity entity);
float troopLimit(const entt::registry& registry, entt::entity entity);

// Coste en tropas de conquistar cada celda del objetivo.
std::size_t attackResistance(const entt::registry& registry, const Target& target);

std::size_t landCellCount(const Map& map);

} // namespace nation
