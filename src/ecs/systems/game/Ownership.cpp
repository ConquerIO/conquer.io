#include "ecs/systems/game/Ownership.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/resources/MatchState.hpp"
#include "world/MapTopology.hpp"
#include <algorithm>
#include <limits>

using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace ownership {

namespace {

// Suma `delta` a la costa de `nation` por cada celda de agua vecina de (x, y).
void updateCoast(entt::registry& registry, const Map& map, entt::entity nation, int x, int y, int delta)
{
    if (nation == entt::null) return;

    Coast& coast = registry.get<Coast>(nation);
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (int i = 0; i < 4; ++i) {
        const int nx = x + NEIGHBOR_X[i];
        const int ny = y + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;
        if (!map.getCell(nx, ny).isWater) continue;

        const int index = ny * columns + nx;
        if (delta > 0) {
            ++coast.water[index];
        } else {
            auto it = coast.water.find(index);
            if (it != coast.water.end() && --it->second == 0) coast.water.erase(it);
        }
    }
}

// Añade o quita la celda (x, y) de la forma del territorio de `nation`.
void updateShape(TerritoryShape& shape, int x, int y, int delta)
{
    shape.cells += delta;
    shape.columnSum += static_cast<std::int64_t>(x) * delta;
    shape.rowSum += static_cast<std::int64_t>(y) * delta;
    shape.rowCells[static_cast<std::size_t>(y)] += delta;
    shape.columnCells[static_cast<std::size_t>(x)] += delta;

    if (delta > 0) {
        shape.minColumn = std::min(shape.minColumn, x);
        shape.maxColumn = std::max(shape.maxColumn, x);
        shape.minRow = std::min(shape.minRow, y);
        shape.maxRow = std::max(shape.maxRow, y);
        return;
    }

    if (shape.cells == 0) {
        shape.minColumn = shape.minRow = std::numeric_limits<int>::max();
        shape.maxColumn = shape.maxRow = std::numeric_limits<int>::min();
        return;
    }

    // Si se ha vaciado una fila o columna del borde, la caja encoge hasta la siguiente ocupada
    while (shape.rowCells[static_cast<std::size_t>(shape.minRow)] == 0) ++shape.minRow;
    while (shape.rowCells[static_cast<std::size_t>(shape.maxRow)] == 0) --shape.maxRow;
    while (shape.columnCells[static_cast<std::size_t>(shape.minColumn)] == 0) ++shape.minColumn;
    while (shape.columnCells[static_cast<std::size_t>(shape.maxColumn)] == 0) --shape.maxColumn;
}

}

entt::entity transferCell(entt::registry& registry, Map& map, int x, int y, entt::entity newOwner)
{
    TerritoryCell& cell = map.getCell(x, y);
    const entt::entity previous = cell.owner;
    if (previous == newOwner) return previous;

    MapTopology& topology = registry.ctx().get<MapTopology>();
    const int region = topology.regionAt(x, y);

    if (previous != entt::null) {
        Territory& lost = registry.get<Territory>(previous);
        if (lost.cells > 0) --lost.cells;
        updateCoast(registry, map, previous, x, y, -1);

        updateShape(registry.get<TerritoryShape>(previous), x, y, -1);

        auto& presence = registry.get<RegionPresence>(previous).cells;
        auto it = presence.find(region);
        if (it != presence.end() && --it->second == 0) presence.erase(it);
    } else {
        --topology.regions[static_cast<std::size_t>(region)].neutralCells;
    }

    cell.owner = newOwner;

    if (newOwner != entt::null) {
        ++registry.get<Territory>(newOwner).cells;
        updateCoast(registry, map, newOwner, x, y, +1);
        ++registry.get<RegionPresence>(newOwner).cells[region];
        updateShape(registry.get<TerritoryShape>(newOwner), x, y, +1);
    } else {
        ++topology.regions[static_cast<std::size_t>(region)].neutralCells;
    }

    registry.ctx().get<MapChanges>().cells.push_back(
        static_cast<std::size_t>(y) * map.getWidth() + static_cast<std::size_t>(x));
    return previous;
}

} // namespace ownership
