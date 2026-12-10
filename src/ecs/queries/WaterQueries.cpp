#include "ecs/queries/WaterQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include <algorithm>

using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace water {

void collectWaterNeighbors(const Map& map, entt::entity entity, std::vector<WaterPathfinder::Cell>& out)
{
    out.clear();
    if (entity == entt::null) return;

    const int cols = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            const TerritoryCell& cell = map.getCell(x, y);
            if (cell.owner != entity) continue;

            for (int i = 0; i < 4; ++i) {
                const int nx = x + NEIGHBOR_X[i];
                const int ny = y + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= cols || ny >= rows) continue;

                if (!map.getCell(nx, ny).isWater) continue;

                const WaterPathfinder::Cell candidate{nx, ny};
                if (std::find(out.begin(), out.end(), candidate) == out.end()) {
                    out.push_back(candidate);
                }
            }
        }
    }
}

NeutralLandInfo analyzeNeutralLand(const Map& map, entt::entity owner, int startX, int startY)
{
    NeutralLandInfo info;

    if (startX < 0 || startY < 0
        || startX >= static_cast<int>(map.getWidth())
        || startY >= static_cast<int>(map.getHeight())) {
        return info;
    }

    const TerritoryCell& start = map.getCell(startX, startY);
    if (start.isWater || start.owner != entt::null) {
        return info;
    }

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());
    const std::size_t cellCount = map.getWidth() * map.getHeight();

    std::vector<unsigned char> visited(cellCount, 0);
    std::vector<int> queue;
    queue.reserve(cellCount);

    const int startIndex = startY * width + startX;
    visited[startIndex] = 1;
    queue.push_back(startIndex);

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int current = queue[head];
        const int cx = current % width;
        const int cy = current / width;
        const TerritoryCell& cell = map.getCell(cx, cy);

        if (owner != entt::null && cell.owner == owner) {
            info.touchesOwner = true;
        }

        for (int i = 0; i < 4; ++i) {
            const int nx = cx + NEIGHBOR_X[i];
            const int ny = cy + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;

            const TerritoryCell& neighbor = map.getCell(nx, ny);

            if (neighbor.isWater) {
                if (cell.owner == entt::null) {
                    const WaterPathfinder::Cell water{nx, ny};
                    if (std::find(info.waterCells.begin(), info.waterCells.end(), water)
                        == info.waterCells.end()) {
                        info.waterCells.push_back(water);
                    }
                }
                continue;
            }

            const int neighborIndex = ny * width + nx;
            if (visited[neighborIndex]) continue;

            visited[neighborIndex] = 1;
            queue.push_back(neighborIndex);
        }
    }

    info.valid = true;
    return info;
}

bool touchesWater(const Map& map, entt::entity entity)
{
    if (entity == entt::null) return false;

    const int cols = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (int y = 0; y < rows; ++y)
    {
        for (int x = 0; x < cols; ++x)
        {
            if (map.getCell(x, y).owner != entity) continue;

            for (int i = 0; i < 4; ++i)
            {
                const int nx = x + NEIGHBOR_X[i];
                const int ny = y + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= cols || ny >= rows) continue;

                if (map.getCell(nx, ny).isWater) return true;
            }
        }
    }

    return false;
}

WaterPathfinder::Route boatRoute(entt::registry& registry, entt::entity from, entt::entity to)
{
    const Map& map = registry.ctx().get<Map>();
    std::vector<WaterPathfinder::Cell> fromWater;
    std::vector<WaterPathfinder::Cell> toWater;

    collectWaterNeighbors(map, from, fromWater);
    collectWaterNeighbors(map, to, toWater);

    return registry.ctx().get<WaterPathfinder>().findRouteFromAny(map, fromWater, toWater);
}

bool canTravelByWater(entt::registry& registry, entt::entity from, entt::entity to)
{
    return boatRoute(registry, from, to).exists;
}

bool canBoatToNeutral(entt::registry& registry, entt::entity owner, int x, int y)
{
    if (owner == entt::null) return false;

    const Map& map = registry.ctx().get<Map>();
    const NeutralLandInfo info = analyzeNeutralLand(map, owner, x, y);
    if (!info.valid || info.touchesOwner || info.waterCells.empty()) {
        return false;
    }

    std::vector<WaterPathfinder::Cell> fromWater;
    collectWaterNeighbors(map, owner, fromWater);

    return registry.ctx().get<WaterPathfinder>().findRouteFromAny(map, fromWater, info.waterCells).exists;
}

bool isNeutralLandReachableByLand(const entt::registry& registry, entt::entity owner, int x, int y)
{
    if (owner == entt::null) return false;

    const NeutralLandInfo info = analyzeNeutralLand(registry.ctx().get<Map>(), owner, x, y);
    return info.valid && info.touchesOwner;
}

} // namespace water
