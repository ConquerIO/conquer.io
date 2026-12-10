#include "ecs/systems/game/NavalAssaultSystem.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/resources/Fleet.hpp"
#include "ecs/resources/MatchState.hpp"
#include "world/Map.hpp"
#include <algorithm>
#include <cmath>

using territory::Cell;
using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace naval_assault_system {

namespace {

bool expand(entt::registry& registry, NavalAssault& assault)
{
    if (assault.owner == entt::null) return false;
    if (assault.fuel < assault.resistance) return false;

    Map& map = registry.ctx().get<Map>();
    MapChanges& changes = registry.ctx().get<MapChanges>();
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    const std::size_t resistance = std::max<std::size_t>(1, assault.resistance);
    const entt::entity owner = assault.owner;
    Territory& ownerTerritory = registry.get<Territory>(owner);

    std::vector<Cell> captured;
    std::vector<entt::entity> previousOwners;
    std::size_t spent = 0;

    for (const Cell& cell : assault.frontier)
    {
        if (spent + resistance > assault.fuel) break;

        const int x = cell.first;
        const int y = cell.second;
        if (x < 0 || y < 0 || x >= columns || y >= rows) continue;

        TerritoryCell& land = map.getCell(x, y);
        if (!territory::isConquerable(land, assault.target)) continue;

        const entt::entity previous = land.owner;
        previousOwners.push_back(previous);
        if (previous != entt::null) {
            Territory& lost = registry.get<Territory>(previous);
            if (lost.cells > 0) --lost.cells;
        }
        land.owner = owner;
        ++ownerTerritory.cells;
        changes.cells.push_back(static_cast<std::size_t>(y) * columns + x);
        captured.push_back(cell);
        spent += resistance;
    }

    if (captured.empty()) return false;

    assault.fuel -= spent;

    // La frontera local se reconstruye solo desde las celdas tomadas por el
    // barco. Las celdas ya conquistadas dejan de ser candidatas.
    std::vector<Cell> nextFrontier;
    nextFrontier.reserve(captured.size() * 4);
    for (const Cell& cell : captured)
    {
        for (int i = 0; i < 4; ++i)
        {
            const int nx = cell.first + NEIGHBOR_X[i];
            const int ny = cell.second + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            const Cell candidate{nx, ny};
            if (!territory::isConquerable(map.getCell(nx, ny), assault.target)) continue;
            if (std::find(nextFrontier.begin(), nextFrontier.end(), candidate) == nextFrontier.end())
            {
                nextFrontier.push_back(candidate);
            }
        }
    }
    assault.frontier.swap(nextFrontier);

    // La frontera global del dueño se depura: las celdas que han dejado
    // de ser borde se eliminan por la llegada del barco.
    std::vector<Cell>& ownerFrontier = registry.get<Frontier>(owner).cells;
    ownerFrontier.erase(
        std::remove_if(ownerFrontier.begin(), ownerFrontier.end(),
            [&map, owner](const Cell& cell) {
                return !territory::isFrontierCell(map, cell.first, cell.second, owner);
            }),
        ownerFrontier.end());

    for (const Cell& cell : captured)
    {
        if (!territory::isFrontierCell(map, cell.first, cell.second, owner)) continue;
        if (std::find(ownerFrontier.begin(), ownerFrontier.end(), cell) == ownerFrontier.end())
        {
            ownerFrontier.push_back(cell);
        }
    }

    for (std::size_t i = 0; i < captured.size(); ++i)
    {
        const entt::entity victim = previousOwners[i];
        if (victim == entt::null || victim == owner) continue;
        territory::addExposedFrontier(map, victim, registry.get<Frontier>(victim).cells,
                                      captured[i].first, captured[i].second);
    }

    ++changes.version;
    return true;
}

}

void start(entt::registry& registry, const Boat& boat)
{
    const entt::entity owner = boat.getOwner();
    if (!nation::alive(registry, owner)) return;

    const Target target = boat.getAssaultTarget();
    if (target.isNone()) return;
    if (target.isEnemy() && target.getEntity() == entt::null) return;

    const Map& map = registry.ctx().get<Map>();
    const int landingX = static_cast<int>(std::floor(boat.getTarget().x));
    const int landingY = static_cast<int>(std::floor(boat.getTarget().y));
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    if (landingX < 0 || landingY < 0 || landingX >= columns || landingY >= rows) return;

    NavalAssault assault;
    assault.owner = owner;
    assault.target = target;
    assault.fuel = static_cast<std::size_t>(boat.getTroops());
    assault.resistance = std::max<std::size_t>(1, nation::attackResistance(registry, target));
    assault.landing = {landingX, landingY};

    for (int i = 0; i < 4; ++i)
    {
        const int nx = landingX + NEIGHBOR_X[i];
        const int ny = landingY + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

        const Cell candidate{nx, ny};
        if (!territory::isConquerable(map.getCell(nx, ny), target)) continue;
        if (std::find(assault.frontier.begin(), assault.frontier.end(), candidate)
            == assault.frontier.end())
        {
            assault.frontier.push_back(candidate);
        }
    }

    if (assault.frontier.empty()) return;

    registry.ctx().get<Fleet>().assaults.push_back(std::move(assault));
}

void update(entt::registry& registry, float deltaTime)
{
    std::vector<NavalAssault>& assaults = registry.ctx().get<Fleet>().assaults;
    if (assaults.empty()) return;

    for (auto it = assaults.begin(); it != assaults.end(); )
    {
        NavalAssault& assault = *it;

        const bool ownerAlive = nation::alive(registry, assault.owner);
        const bool targetAlive = !assault.target.isEnemy()
            || nation::alive(registry, assault.target.getEntity());

        if (!ownerAlive || !targetAlive
            || assault.frontier.empty()
            || assault.fuel < assault.resistance)
        {
            it = assaults.erase(it);
            continue;
        }

        assault.timer += deltaTime;
        bool finished = false;
        while (assault.timer >= ATTACK_INTERVAL)
        {
            assault.timer -= ATTACK_INTERVAL;
            if (!expand(registry, assault)
                || assault.frontier.empty()
                || assault.fuel < assault.resistance)
            {
                finished = true;
                break;
            }
        }

        if (finished) it = assaults.erase(it);
        else ++it;
    }
}

} // namespace naval_assault_system
