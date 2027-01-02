#pragma once
#include "world/Map.hpp"
#include <entt/entt.hpp>

// Único punto donde una celda de tierra cambia de dueño.
namespace ownership {

/*
    Da la celda (x, y) a `newOwner` y mantiene coherente todo lo que depende
    del dueño: los contadores Territory del dueño anterior y del nuevo, la
    costa (Coast), la presencia por región (RegionPresence) y la forma
    (TerritoryShape) de ambos, las
    celdas neutrales de la región (MapTopology) y la lista de celdas a
    repintar (MapChanges).
    Devuelve el dueño anterior (entt::null si era neutral).
*/
entt::entity transferCell(entt::registry& registry, Map& map, int x, int y, entt::entity newOwner);

} // namespace ownership
