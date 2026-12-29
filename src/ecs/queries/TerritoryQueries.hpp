#pragma once
#include "ecs/components/game/Target.hpp"
#include "world/Map.hpp"
#include <entt/entt.hpp>
#include <utility>
#include <vector>

// Consultas y utilidades sobre el territorio y la frontera de las naciones.
namespace territory {

// Desplazamientos de los 4 vecinos: arriba, abajo, izquierda, derecha.
constexpr int NEIGHBOR_X[4] = {0, 0, -1, 1};
constexpr int NEIGHBOR_Y[4] = {-1, 1, 0, 0};

using Cell = std::pair<int, int>;

bool isConquerable(const TerritoryCell& cell, const Target& target);

// Celda propia con algún vecino de tierra neutral o enemiga.
bool isFrontierCell(const Map& map, int x, int y, entt::entity owner);

void rebuildFrontier(const Map& map, entt::entity owner, std::vector<Cell>& frontier);

// Añade a la frontera de `victim` las celdas que han quedado expuestas al perder (x, y).
void addExposedFrontier(const Map& map, entt::entity victim, std::vector<Cell>& frontier, int x, int y);

bool hasNeutralFrontier(const Map& map, const std::vector<Cell>& frontier);

// Vecino terrestre aleatorio (opcionalmente evitando aliados) o entt::null.
entt::entity randomNeighbor(entt::registry& registry, entt::entity owner, bool avoidAllies);

bool hasLandBorder(const entt::registry& registry, entt::entity owner, entt::entity other);

// Enemigo al que ataca un aliado y que también es vecino de `owner`.
entt::entity findCoordinatedTarget(const entt::registry& registry, entt::entity owner);

} // namespace territory
