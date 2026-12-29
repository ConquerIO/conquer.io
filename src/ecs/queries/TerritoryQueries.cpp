#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/Random.hpp"
#include <algorithm>

namespace territory {

bool isConquerable(const TerritoryCell& cell, const Target& target)
{
    if (cell.isWater) return false;

    if (target.isLand()) return cell.owner == entt::null;
    if (target.isEnemy()) return cell.owner == target.getEntity();
    return false;
}

bool isFrontierCell(const Map& map, int x, int y, entt::entity owner)
{
    const TerritoryCell& cell = map.getCell(x, y);
    if (cell.isWater || cell.owner != owner) return false;

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    // Es frontera si algún vecino es tierra (neutral) o territorio enemigo.
    for (int i = 0; i < 4; ++i)
    {
        const int nx = x + NEIGHBOR_X[i];
        const int ny = y + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

        const TerritoryCell& neighbor = map.getCell(nx, ny);
        if (!neighbor.isWater && neighbor.owner != owner) return true;
    }

    return false;
}

void rebuildFrontier(const Map& map, entt::entity owner, std::vector<Cell>& frontier)
{
    frontier.clear();

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    for (int y = 0; y < rows; ++y)
    {
        for (int x = 0; x < columns; ++x)
        {
            if (isFrontierCell(map, x, y, owner)) frontier.emplace_back(x, y);
        }
    }
}

void addExposedFrontier(const Map& map, entt::entity victim, std::vector<Cell>& frontier, int x, int y)
{
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (int i = 0; i < 4; ++i)
    {
        const int nx = x + NEIGHBOR_X[i];
        const int ny = y + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

        if (map.getCell(nx, ny).owner != victim) continue;
        if (!isFrontierCell(map, nx, ny, victim)) continue;

        const Cell neighbor{nx, ny};
        if (std::find(frontier.begin(), frontier.end(), neighbor) == frontier.end())
        {
            frontier.push_back(neighbor);
        }
    }
}

bool hasNeutralFrontier(const Map& map, const std::vector<Cell>& frontier)
{
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (const Cell& cell : frontier) {
        for (int i = 0; i < 4; ++i) {
            const int nx = cell.first + NEIGHBOR_X[i];
            const int ny = cell.second + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            const TerritoryCell& neighbor = map.getCell(nx, ny);
            if (!neighbor.isWater && neighbor.owner == entt::null) {
                return true;
            }
        }
    }

    return false;
}

entt::entity randomNeighbor(entt::registry& registry, entt::entity owner, bool avoidAllies)
{
    const Map& map = registry.ctx().get<Map>();
    const AllianceManager& alliances = registry.ctx().get<AllianceManager>();

    std::vector<entt::entity> neighbors;
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (const Cell& cell : registry.get<Frontier>(owner).cells)
    {
        for (int i = 0; i < 4; ++i)
        {
            const int nx = cell.first + NEIGHBOR_X[i];
            const int ny = cell.second + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            const entt::entity neighborOwner = map.getCell(nx, ny).owner;
            if (neighborOwner == entt::null || neighborOwner == owner) continue;

            if (std::find(neighbors.begin(), neighbors.end(), neighborOwner) == neighbors.end())
            {
                neighbors.push_back(neighborOwner);
            }
        }
    }

    // Para que evite atacar a los aliados
    if (avoidAllies) {
        neighbors.erase(std::remove_if(neighbors.begin(), neighbors.end(),
                            [&alliances, owner](entt::entity candidate) {
                                return alliances.areAllied(owner, candidate);
                            }),
                        neighbors.end());
    }

    if (neighbors.empty()) return entt::null;
    return neighbors[registry.ctx().get<Random>().index(neighbors.size())];
}

bool hasLandBorder(const entt::registry& registry, entt::entity owner, entt::entity other){
    if (owner == entt::null || other == entt::null || owner == other) {
        return false;
    }
    if (!registry.valid(owner) || !registry.valid(other)){
        return false;
    }

    const Frontier* frontier = registry.try_get<Frontier>(owner);
    if (frontier == nullptr) {
        return false;
    }

    const Map& map = registry.ctx().get<Map>();
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (const Cell& cell : frontier->cells) {
        for (int i = 0; i < 4; ++i) {
            const int nx = cell.first + NEIGHBOR_X[i];
            const int ny = cell.second + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) {
                continue;
            }

            if (map.getCell(nx, ny).owner == other){
                return true;
            }
        }
    }

    return false;
}

entt::entity findCoordinatedTarget(const entt::registry& registry, entt::entity owner)
{
    const Map& map = registry.ctx().get<Map>();
    const AllianceManager& alliances = registry.ctx().get<AllianceManager>();
    const std::vector<Cell>& frontier = registry.get<Frontier>(owner).cells;

    for (entt::entity other : nation::ordered(registry)) {
        if (other == owner) continue;
        if (!alliances.areAllied(owner, other)) continue;

        // Comprueba si el aliado está atacando a otra nación enemiga
        const Target& allyTarget = registry.get<Attack>(other).target;
        if (!allyTarget.isEnemy()) continue;

        const entt::entity enemy = allyTarget.getEntity();
        if (enemy == entt::null || enemy == owner) continue;
        if (alliances.areAllied(owner, enemy)) continue; // evita a sus aliados

        // Recorre la frontera y mira los 4 vecinos de cada celda
        for (const Cell& cell : frontier) {
            for (int i = 0; i < 4; ++i) {
                const int nx = cell.first + NEIGHBOR_X[i];
                const int ny = cell.second + NEIGHBOR_Y[i];

                if (nx < 0 || ny < 0 || nx >= static_cast<int>(map.getWidth())
                    || ny >= static_cast<int>(map.getHeight())) {
                    continue;
                }

                if (map.getCell(nx, ny).owner == enemy) {
                    return enemy;
                }
            }
        }
    }

    return entt::null;
}

} // namespace territory
