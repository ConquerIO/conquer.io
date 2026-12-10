#include "ecs/systems/game/ExpansionSystem.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/resources/MatchState.hpp"
#include "world/Map.hpp"

using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace expansion_system {

bool expand(entt::registry& registry, entt::entity owner)
{
    Attack& attack = registry.get<Attack>(owner);
    const Target& target = attack.target;
    if (target.isNone()) return false;

    // Si el ataque es mutuo, los dos ataques chocan y se reduce el combustible de ambos.
    if (target.isEnemy())
    {
        const entt::entity enemy = target.getEntity();
        if (registry.valid(enemy) && registry.get<Attack>(enemy).target.getEntity() == owner)
        {
            Attack& enemyAttack = registry.get<Attack>(enemy);
            const std::size_t mine = attack.fuel;
            enemyAttack.fuel = enemyAttack.fuel > mine ? enemyAttack.fuel - mine : 0;
            attack.fuel = 0;
            return false;
        }
    }

    const std::size_t fuel = attack.fuel;
    if (fuel == 0) return false;

    Map& map = registry.ctx().get<Map>();
    MapChanges& changes = registry.ctx().get<MapChanges>();

    std::vector<territory::Cell>& frontier = registry.get<Frontier>(owner).cells;
    if (frontier.empty())
    {
        territory::rebuildFrontier(map, owner, frontier);
        if (frontier.empty()) return false;
    }

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    Territory& ownerTerritory = registry.get<Territory>(owner);
    std::vector<territory::Cell> captured;
    std::vector<entt::entity> previousOwners;
    std::size_t spent = 0;
    const std::size_t resistance = attack.resistance;

    for (const territory::Cell& cell : frontier)
    {
        if (spent + resistance > fuel) break;
        const int x = cell.first;
        const int y = cell.second;
        if (map.getCell(x, y).owner != owner) continue;

        for (int i = 0; i < 4 && spent + resistance <= fuel; ++i)
        {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            TerritoryCell& neighbor = map.getCell(nx, ny);
            if (!territory::isConquerable(neighbor, target)) continue;

            const entt::entity previous = neighbor.owner;
            previousOwners.push_back(previous);
            if (previous != entt::null) {
                Territory& lost = registry.get<Territory>(previous);
                if (lost.cells > 0) --lost.cells;
            }
            neighbor.owner = owner;
            ++ownerTerritory.cells;
            changes.cells.push_back(static_cast<std::size_t>(ny) * columns + nx);
            captured.emplace_back(nx, ny);
            spent += resistance;
        }
    }

    if (captured.empty()) return false;
    ++changes.version;

    attack.fuel = fuel - spent;

    std::vector<territory::Cell> nextFrontier;
    nextFrontier.reserve(frontier.size() + captured.size());
    for (const territory::Cell& cell : frontier)
    {
        if (territory::isFrontierCell(map, cell.first, cell.second, owner))
            nextFrontier.push_back(cell);
    }
    for (const territory::Cell& cell : captured)
    {
        if (territory::isFrontierCell(map, cell.first, cell.second, owner))
            nextFrontier.push_back(cell);
    }
    frontier.swap(nextFrontier);

    for (std::size_t i = 0; i < captured.size(); ++i)
    {
        const entt::entity victim = previousOwners[i];
        if (victim == entt::null || victim == owner) continue;
        territory::addExposedFrontier(map, victim, registry.get<Frontier>(victim).cells,
                                      captured[i].first, captured[i].second);
    }

    return true;
}

} // namespace expansion_system
