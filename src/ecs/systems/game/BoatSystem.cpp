#include "ecs/systems/game/BoatSystem.hpp"
#include "ecs/components/game/Boat.hpp"
#include "ecs/components/game/NavalAssault.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/factories/BoatFactory.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/WaterQueries.hpp"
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

// Avanza el barco BOAT_SPEED celdas por segundo siguiendo su ruta.
void move(Position& position, Waypoints& route, float deltaTime)
{
    if (route.arrived() || deltaTime <= 0.0f) return;

    float remaining = BOAT_SPEED * deltaTime;

    while (remaining > 0.0f && !route.arrived()) {
        const Vector2 waypoint = route.path[route.next];
        const float dx = waypoint.x - position.value.x;
        const float dy = waypoint.y - position.value.y;
        const float distance = std::sqrt(dx * dx + dy * dy);

        if (distance <= remaining) {
            position.value = waypoint;
            remaining -= distance;
            ++route.next;
        } else {
            position.value.x += dx / distance * remaining;
            position.value.y += dy / distance * remaining;
            remaining = 0.0f;
        }
    }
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

    boat_factory::createBoat(registry, owner, toWaypoints(route), Target::enemy(destination), troops);
    return true;
}

bool spawnBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y, unsigned long troops)
{
    if (!nation::alive(registry, owner) || troops < 1) return false;

    const Map& map = registry.ctx().get<Map>();
    const water::NeutralLandInfo info = water::analyzeNeutralLand(registry, owner, x, y);
    if (!info.valid || info.touchesOwner || info.waterCells.empty()) {
        return false;
    }

    std::vector<WaterPathfinder::Cell> fromWater;
    water::collectWaterNeighbors(registry, owner, fromWater);

    const WaterPathfinder::Route route =
        registry.ctx().get<WaterPathfinder>().findRouteFromAny(map, fromWater, info.waterCells);
    if (!route.exists || route.path.empty()) return false;

    if (!embark(registry, owner, troops)) return false;

    boat_factory::createBoat(registry, owner, toWaypoints(route), Target::land(), troops);
    return true;
}

void decay(entt::registry& registry)
{
    std::vector<entt::entity> sunk;
    for (auto [entity, boat] : registry.view<Boat>().each()) {
        boat.troops = static_cast<unsigned long>(
            (static_cast<unsigned long long>(boat.troops) * 99ULL) / 100ULL);
        if (boat.troops < 1) sunk.push_back(entity);
    }
    registry.destroy(sunk.begin(), sunk.end());
}

void update(entt::registry& registry, float deltaTime)
{
    std::vector<entt::entity> lost;
    std::vector<entt::entity> arrived;

    for (auto [entity, boat, position, route] : registry.view<const Boat, Position, Waypoints>().each()) {
        const bool ownerAlive = nation::alive(registry, boat.owner);
        const bool targetAlive = !boat.assault_target.isEnemy()
            || nation::alive(registry, boat.assault_target.getEntity());

        if (!ownerAlive || !targetAlive) {
            lost.push_back(entity);
            continue;
        }

        move(position, route, deltaTime);
        if (route.arrived()) arrived.push_back(entity);
    }

    registry.destroy(lost.begin(), lost.end());

    // El barco se consume, pero sus tropas siguen como asalto naval.
    for (entt::entity entity : arrived) {
        const Boat boat = registry.get<Boat>(entity);
        const Vector2 landing = registry.get<Waypoints>(entity).destination();
        naval_assault_system::start(registry, boat, landing);
        registry.destroy(entity);
    }
}

void forgetNation(entt::registry& registry, entt::entity dead)
{
    std::vector<entt::entity> doomed;

    for (auto [entity, boat] : registry.view<const Boat>().each()) {
        if (boat.owner == dead
            || (boat.assault_target.isEnemy() && boat.assault_target.getEntity() == dead)) {
            doomed.push_back(entity);
        }
    }

    for (auto [entity, assault] : registry.view<const NavalAssault>().each()) {
        if (assault.owner == dead
            || (assault.target.isEnemy() && assault.target.getEntity() == dead)) {
            doomed.push_back(entity);
        }
    }

    registry.destroy(doomed.begin(), doomed.end());
}

bool isNeutralIslandClaimed(const entt::registry& registry, const std::vector<WaterPathfinder::Cell>& waterCells)
{
    for (auto [entity, boat, route] : registry.view<const Boat, const Waypoints>().each()) {
        if (!boat.assault_target.isLand()) continue;

        const Vector2 target = route.destination();
        const WaterPathfinder::Cell cell{
            static_cast<int>(std::floor(target.x)),
            static_cast<int>(std::floor(target.y))
        };

        if (std::find(waterCells.begin(), waterCells.end(), cell) != waterCells.end()) {
            return true;
        }
    }

    for (auto [entity, assault] : registry.view<const NavalAssault>().each()) {
        if (!assault.target.isLand()) continue;

        if (std::find(waterCells.begin(), waterCells.end(), assault.landing) != waterCells.end()) {
            return true;
        }
    }

    return false;
}

} // namespace boat_system
