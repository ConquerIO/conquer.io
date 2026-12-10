#pragma once
#include "world/WaterPathfinder.hpp"
#include <entt/entt.hpp>
#include <vector>

namespace boat_system {

// Lanza un barco contra otra nación. Las tropas se descuentan definitivamente.
bool spawnBoat(entt::registry& registry, entt::entity owner, entt::entity destination, unsigned long troops);

// Lanza un barco hacia una isla neutral que contiene la celda (x, y).
bool spawnBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y, unsigned long troops);

// Mueve los barcos y convierte en desembarco los que llegan.
void update(entt::registry& registry, float deltaTime);

// Desgaste del 1 % de las tropas embarcadas por tick.
void decay(entt::registry& registry);

// Elimina barcos y desembarcos de/contra una nación eliminada.
void forgetNation(entt::registry& registry, entt::entity nation);

// true si algún barco o desembarco ya se dirige a esa isla neutral.
bool isNeutralIslandClaimed(const entt::registry& registry, const std::vector<WaterPathfinder::Cell>& waterCells);

} // namespace boat_system
