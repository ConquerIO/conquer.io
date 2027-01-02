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

// Analiza la masa de tierra que contiene la celda neutral (x, y): si el dueño
// ya tiene territorio en ella y dónde se puede desembarcar. Usa MapTopology.
NeutralLandInfo analyzeNeutralLand(const entt::registry& registry, entt::entity owner, int x, int y);

// Agua vecina de las celdas neutrales de una región (ordenada por índice).
void neutralCoast(const entt::registry& registry, int region, std::vector<WaterPathfinder::Cell>& out);

// Camino por agua entre dos naciones (calcula la ruta: usar solo al lanzar el barco).
WaterPathfinder::Route boatRoute(entt::registry& registry, entt::entity from, entt::entity to);
// Si existe ruta por agua entre dos naciones (sin calcularla: costas en el mismo cuerpo de agua).
bool canTravelByWater(const entt::registry& registry, entt::entity from, entt::entity to);

bool canBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y);
bool isNeutralLandReachableByLand(const entt::registry& registry, entt::entity owner, int x, int y);

} // namespace water
