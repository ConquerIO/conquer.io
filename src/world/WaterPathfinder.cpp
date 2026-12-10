#include "world/WaterPathfinder.hpp"
#include <algorithm>

namespace
{
constexpr int NEIGHBOR_X[4] = { 0, 0, -1, 1 };
constexpr int NEIGHBOR_Y[4] = { -1, 1, 0, 0 };
}

void WaterPathfinder::invalidate()
{
    cachedTo = {-1, -1};
    dist.clear();
    next.clear();
}

bool WaterPathfinder::isWaterCell(Cell cell) const
{
    if (cell.first < 0 || cell.second < 0) return false;

    const auto x = static_cast<std::size_t>(cell.first);
    const auto y = static_cast<std::size_t>(cell.second);
    if (x >= map->getWidth() || y >= map->getHeight()) return false;

    return map->getCell(x, y).isWater;
}

int WaterPathfinder::indexOf(Cell cell) const
{
    return cell.second * static_cast<int>(map->getWidth()) + cell.first;
}

bool WaterPathfinder::buildDistanceField(Cell to)
{
    if (!isWaterCell(to)) return false;

    const std::size_t cellCount = map->getWidth() * map->getHeight();
    if (cachedTo == to && dist.size() == cellCount && !next.empty()) {
        return true;
    }

    dist.assign(cellCount, -1);
    next.assign(cellCount, -1);
    cachedTo = to;

    const int width = static_cast<int>(map->getWidth());
    const int height = static_cast<int>(map->getHeight());

    std::vector<int> queue;
    queue.reserve(cellCount);

    const int start = indexOf(to);
    dist[start] = 0;
    queue.push_back(start);

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int current = queue[head];
        const int x = current % width;
        const int y = current / width;

        for (int i = 0; i < 4; ++i) {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;

            const auto ux = static_cast<std::size_t>(nx);
            const auto uy = static_cast<std::size_t>(ny);
            if (!map->getCell(ux, uy).isWater) continue;

            const int neighbor = indexOf({nx, ny});
            if (dist[neighbor] != -1) continue;

            dist[neighbor] = dist[current] + 1;
            next[neighbor] = current;
            queue.push_back(neighbor);
        }
    }

    return true;
}

bool WaterPathfinder::buildDistanceFieldMulti(const std::vector<Cell>& targets){
    const std::size_t cellCount = map->getWidth() * map->getHeight();
    dist.assign(cellCount, -1);
    next.assign(cellCount, -1);
    cachedTo = {-1, -1};

    const int width = static_cast<int>(map->getWidth());
    const int height = static_cast<int>(map->getHeight());

    std::vector<int> queue;
    queue.reserve(cellCount);

    for (const Cell& target : targets) {
        if (!isWaterCell(target)) continue;

        const int index = indexOf(target);
        if (dist[index] == 0) continue;

        dist[index] = 0;
        queue.push_back(index);
    }

    if (queue.empty()) return false;

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int current = queue[head];
        const int x = current % width;
        const int y = current / width;

        for (int i = 0; i < 4; ++i) {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;

            const auto ux = static_cast<std::size_t>(nx);
            const auto uy = static_cast<std::size_t>(ny);
            if (!map->getCell(ux, uy).isWater) continue;

            const int neighbor = indexOf({nx, ny});
            if (dist[neighbor] != -1) continue;

            dist[neighbor] = dist[current] + 1;
            next[neighbor] = current;
            queue.push_back(neighbor);
        }
    }

    return true;
}

WaterPathfinder::Route WaterPathfinder::findRoute(const Map& queryMap, Cell from, Cell to, Cell boat)
{
    map = &queryMap;
    Route route;
    if (!buildDistanceField(to)) return route;
    if (!isWaterCell(from)) return route;

    const int fromIndex = indexOf(from);
    if (dist[fromIndex] < 0) return route;

    route.exists = true;
    route.distance = dist[fromIndex];

    const int width = static_cast<int>(map->getWidth());
    const int toIndex = indexOf(to);

    route.path.reserve(static_cast<std::size_t>(route.distance) + 1);
    for (int current = fromIndex, step = 0;
         current != -1 && current != toIndex && step <= route.distance;
         current = next[current], ++step) {
        route.path.push_back({current % width, current / width});
    }
    route.path.push_back(to);

    if (!isWaterCell(boat)) return route;

    const int boatIndex = indexOf(boat);
    route.boatOnRoute =
        std::find(route.path.begin(), route.path.end(), boat) != route.path.end();

    if (!route.boatOnRoute) return route;
    if (boatIndex == toIndex) return route; // El barco ya está en Q.

    const int nextIndex = next[boatIndex];
    if (nextIndex < 0) return route;

    route.hasNextStep = true;
    route.nextStep = {nextIndex % width, nextIndex / width};
    return route;
}

WaterPathfinder::Route WaterPathfinder::findRouteFromAny(const Map& queryMap, const std::vector<Cell>& fromCells,const std::vector<Cell>& toCells){
    map = &queryMap;
    Route route;
    if (fromCells.empty() || toCells.empty()) return route;
    if (!buildDistanceFieldMulti(toCells)) return route;

    const int width = static_cast<int>(map->getWidth());
    int bestSource = -1;

    for (const Cell& from : fromCells) {
        if (!isWaterCell(from)) continue;

        const int index = indexOf(from);
        if (dist[index] < 0) continue;

        if (bestSource == -1 || dist[index] < dist[bestSource]) {
            bestSource = index;
        }
    }

    if (bestSource < 0) return route;

    route.exists = true;
    route.distance = dist[bestSource];

    for (int current = bestSource; current != -1; current = next[current]) {
        route.path.push_back({current % width, current / width});
        if (dist[current] == 0) break;
    }

    route.boatOnRoute = true;

    if (dist[bestSource] > 0) {
        const int nextIndex = next[bestSource];
        if (nextIndex >= 0) {
            route.hasNextStep = true;
            route.nextStep = {nextIndex % width, nextIndex / width};
        }
    }

    return route;
}
