#pragma once
#include "world/Map.hpp"
#include "world/WaterPathfinder.hpp"
#include <entt/entt.hpp>
#include <vector>

// Consultas sobre el agua: costas, islas neutrales y rutas de barcos.
namespace water {

struct NeutralLandInfo {
    bool valid = false;
    bool touchesOwner = false;
    std::vector<WaterPathfinder::Cell> waterCells;
};

// Celdas de agua vecinas del territorio de `entity` (de su componente Coast),
// ordenadas por índice de celda.
void collectWaterNeighbors(const entt::registry& registry, entt::entity entity, std::vector<WaterPathfinder::Cell>& out);

// Analiza la masa de tierra neutral que contiene (x, y).
NeutralLandInfo analyzeNeutralLand(const Map& map, entt::entity owner, int x, int y);

// Camino por agua entre dos naciones.
WaterPathfinder::Route boatRoute(entt::registry& registry, entt::entity from, entt::entity to);
bool canTravelByWater(entt::registry& registry, entt::entity from, entt::entity to);

bool canBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y);
bool isNeutralLandReachableByLand(const entt::registry& registry, entt::entity owner, int x, int y);

} // namespace water
