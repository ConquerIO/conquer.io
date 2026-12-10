#include "ecs/systems/game/BoatSystem.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/WaterQueries.hpp"
#include "ecs/resources/Fleet.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include "ecs/systems/game/NavalAssaultSystem.hpp"
#include <algorithm>
#include <cmath>

namespace boat_system {

namespace {

// El barco navega por los centros de las celdas del camino.
std::vector<Vector2> toWaypoints(const WaterPathfinder::Route& route)
{
    std::vector<Vector2> path;
    path.reserve(route.path.size());
    for (const auto& cell : route.path) {
        path.push_back(Vector2{
            static_cast<float>(cell.first) + 0.5f,
            static_cast<float>(cell.second) + 0.5f
        });
    }
    return path;
}

// Reserva las tropas del barco: es su propio combustible y no se devuelve.
bool embark(entt::registry& registry, entt::entity owner, unsigned long& troops)
{
    Troops& available = registry.get<Troops>(owner);
    if (available.value < static_cast<std::size_t>(troops)) {
        troops = static_cast<unsigned long>(available.value);
    }
    if (troops < 1) return false;
    available.value -= static_cast<std::size_t>(troops);
    return true;
}

}

bool spawnBoat(entt::registry& registry, entt::entity owner, entt::entity destination, unsigned long troops)
{
    if (!nation::alive(registry, owner) || !nation::alive(registry, destination) || troops < 1) return false;

    const WaterPathfinder::Route route = water::boatRoute(registry, owner, destination);
    if (!route.exists || route.path.empty()) return false;

    if (!embark(registry, owner, troops)) return false;

    // Igual que un ataque terrestre, lanzar un barco rompe la alianza.
    combat::breakAllianceOnAttack(registry, owner, destination);

    registry.ctx().get<Fleet>().boats.emplace_back(
        owner, toWaypoints(route), Target::enemy(destination), troops);
    return true;
}

bool spawnBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y, unsigned long troops)
{
    if (!nation::alive(registry, owner) || troops < 1) return false;

    const Map& map = registry.ctx().get<Map>();
    const water::NeutralLandInfo info = water::analyzeNeutralLand(map, owner, x, y);
    if (!info.valid || info.touchesOwner || info.waterCells.empty()) {
        return false;
    }

    std::vector<WaterPathfinder::Cell> fromWater;
    water::collectWaterNeighbors(map, owner, fromWater);

    const WaterPathfinder::Route route =
        registry.ctx().get<WaterPathfinder>().findRouteFromAny(map, fromWater, info.waterCells);
    if (!route.exists || route.path.empty()) return false;

    if (!embark(registry, owner, troops)) return false;

    registry.ctx().get<Fleet>().boats.emplace_back(
        owner, toWaypoints(route), Target::land(), troops);
    return true;
}

void decay(entt::registry& registry)
{
    std::vector<Boat>& boats = registry.ctx().get<Fleet>().boats;
    for (auto it = boats.begin(); it != boats.end(); ) {
        it->decayTroops();
        if (it->getTroops() < 1) it = boats.erase(it);
        else ++it;
    }
}

void update(entt::registry& registry, float deltaTime)
{
    std::vector<Boat>& boats = registry.ctx().get<Fleet>().boats;
    for (std::size_t i = 0; i < boats.size(); ) {
        Boat& boat = boats[i];
        const Target& assaultTarget = boat.getAssaultTarget();

        const bool ownerAlive = nation::alive(registry, boat.getOwner());
        const bool targetAlive = !assaultTarget.isEnemy()
            || nation::alive(registry, assaultTarget.getEntity());

        if (!ownerAlive || !targetAlive) {
            boats.erase(boats.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }

        boat.update(deltaTime);
        if (boat.hasArrived()) {
            // El barco se consume, pero sus tropas siguen como asalto naval.
            const Boat arrived = boat;
            boats.erase(boats.begin() + static_cast<std::ptrdiff_t>(i));
            naval_assault_system::start(registry, arrived);
        } else {
            ++i;
        }
    }
}

void forgetNation(entt::registry& registry, entt::entity dead)
{
    Fleet& fleet = registry.ctx().get<Fleet>();

    fleet.boats.erase(
        std::remove_if(fleet.boats.begin(), fleet.boats.end(),
            [dead](const Boat& boat) {
                if (boat.getOwner() == dead) return true;
                const Target& target = boat.getAssaultTarget();
                return target.isEnemy() && target.getEntity() == dead;
            }),
        fleet.boats.end());

    fleet.assaults.erase(
        std::remove_if(fleet.assaults.begin(), fleet.assaults.end(),
            [dead](const NavalAssault& assault) {
                if (assault.owner == dead) return true;
                return assault.target.isEnemy() && assault.target.getEntity() == dead;
            }),
        fleet.assaults.end());
}

bool isNeutralIslandClaimed(const entt::registry& registry, const std::vector<WaterPathfinder::Cell>& waterCells)
{
    const Fleet& fleet = registry.ctx().get<Fleet>();

    for (const Boat& boat : fleet.boats) {
        if (!boat.getAssaultTarget().isLand()) continue;

        const Vector2 target = boat.getTarget();
        const WaterPathfinder::Cell cell{
            static_cast<int>(std::floor(target.x)),
            static_cast<int>(std::floor(target.y))
        };

        if (std::find(waterCells.begin(), waterCells.end(), cell) != waterCells.end()) {
            return true;
        }
    }

    for (const NavalAssault& assault : fleet.assaults) {
        if (!assault.target.isLand()) continue;

        if (std::find(waterCells.begin(), waterCells.end(), assault.landing) != waterCells.end()) {
            return true;
        }
    }

    return false;
}

} // namespace boat_system
