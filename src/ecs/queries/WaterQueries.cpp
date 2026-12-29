#include "ecs/queries/WaterQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/components/game/Nation.hpp"
#include "world/MapTopology.hpp"
#include <algorithm>

using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace water {

void collectWaterNeighbors(const entt::registry& registry, entt::entity entity, std::vector<WaterPathfinder::Cell>& out)
{
    out.clear();
    if (entity == entt::null || !registry.valid(entity)) return;

    const Coast* coast = registry.try_get<Coast>(entity);
    if (coast == nullptr) return;

    // Orden por índice de celda para que el resultado no dependa del hash
    std::vector<int> indices;
    indices.reserve(coast->water.size());
    for (const auto& [index, count] : coast->water) indices.push_back(index);
    std::sort(indices.begin(), indices.end());

    const int width = static_cast<int>(registry.ctx().get<Map>().getWidth());
    out.reserve(indices.size());
    for (int index : indices) out.emplace_back(index % width, index / width);
}

NeutralLandInfo analyzeNeutralLand(const entt::registry& registry, entt::entity owner, int startX, int startY)
{
    NeutralLandInfo info;
    const Map& map = registry.ctx().get<Map>();

    if (startX < 0 || startY < 0
        || startX >= static_cast<int>(map.getWidth())
        || startY >= static_cast<int>(map.getHeight())) {
        return info;
    }

    const TerritoryCell& start = map.getCell(startX, startY);
    if (start.isWater || start.owner != entt::null) {
        return info;
    }

    const MapTopology& topology = registry.ctx().get<MapTopology>();
    const int region = topology.regionAt(startX, startY);

    // ¿Tiene el dueño alguna celda en esta masa de tierra?
    if (owner != entt::null && registry.valid(owner)) {
        if (const RegionPresence* presence = registry.try_get<RegionPresence>(owner)) {
            info.touchesOwner = presence->cells.count(region) > 0;
        }
    }

    neutralCoast(registry, region, info.waterCells);
    info.valid = true;
    return info;
}

void neutralCoast(const entt::registry& registry, int region, std::vector<WaterPathfinder::Cell>& out)
{
    out.clear();
    const Map& map = registry.ctx().get<Map>();
    const MapTopology& topology = registry.ctx().get<MapTopology>();
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    // Agua vecina de celdas neutrales de la región (donde puede desembarcar un barco)
    for (int water : topology.regions[static_cast<std::size_t>(region)].coastWater) {
        const int wx = water % columns;
        const int wy = water / columns;
        for (int i = 0; i < 4; ++i) {
            const int nx = wx + NEIGHBOR_X[i];
            const int ny = wy + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;
            const TerritoryCell& land = map.getCell(nx, ny);
            if (land.isWater || land.owner != entt::null || topology.regionAt(nx, ny) != region) continue;
            out.emplace_back(wx, wy);
            break;
        }
    }
}

WaterPathfinder::Route boatRoute(entt::registry& registry, entt::entity from, entt::entity to)
{
    const Map& map = registry.ctx().get<Map>();
    std::vector<WaterPathfinder::Cell> fromWater;
    std::vector<WaterPathfinder::Cell> toWater;

    collectWaterNeighbors(registry, from, fromWater);
    collectWaterNeighbors(registry, to, toWater);

    return registry.ctx().get<WaterPathfinder>().findRouteFromAny(map, fromWater, toWater);
}

bool canTravelByWater(const entt::registry& registry, entt::entity from, entt::entity to)
{
    // Hay ruta si alguna costa de `from` y de `to` comparten cuerpo de agua.
    const Coast* fromCoast = registry.valid(from) ? registry.try_get<Coast>(from) : nullptr;
    const Coast* toCoast = registry.valid(to) ? registry.try_get<Coast>(to) : nullptr;
    if (fromCoast == nullptr || toCoast == nullptr) return false;

    const MapTopology& topology = registry.ctx().get<MapTopology>();
    std::vector<int> bodies;
    for (const auto& [water, count] : fromCoast->water) {
        const int body = topology.waterBodyAt(water);
        if (std::find(bodies.begin(), bodies.end(), body) == bodies.end()) bodies.push_back(body);
    }
    for (const auto& [water, count] : toCoast->water) {
        if (std::find(bodies.begin(), bodies.end(), topology.waterBodyAt(water)) != bodies.end()) return true;
    }
    return false;
}

bool canBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y)
{
    if (owner == entt::null || !registry.valid(owner)) return false;

    const NeutralLandInfo info = analyzeNeutralLand(registry, owner, x, y);
    if (!info.valid || info.touchesOwner || info.waterCells.empty()) {
        return false;
    }

    // Hay ruta si algún punto de desembarco está en un agua que toca la costa del dueño
    const MapTopology& topology = registry.ctx().get<MapTopology>();
    std::vector<int> bodies;
    for (const auto& [water, count] : registry.get<Coast>(owner).water) {
        const int body = topology.waterBodyAt(water);
        if (std::find(bodies.begin(), bodies.end(), body) == bodies.end()) bodies.push_back(body);
    }
    for (const WaterPathfinder::Cell& cell : info.waterCells) {
        const int body = topology.waterBodyAt(cell.second * topology.width + cell.first);
        if (std::find(bodies.begin(), bodies.end(), body) != bodies.end()) return true;
    }
    return false;
}

bool isNeutralLandReachableByLand(const entt::registry& registry, entt::entity owner, int x, int y)
{
    if (owner == entt::null) return false;

    const NeutralLandInfo info = analyzeNeutralLand(registry, owner, x, y);
    return info.valid && info.touchesOwner;
}

} // namespace water
