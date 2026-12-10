#include "world/WaterPathfinder.hpp"
#include <algorithm>
#include <limits>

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
    multiDist.clear();
    multiNext.clear();
    isSource.clear();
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

/*
    BFS desde todos los destinos a la vez. En lugar de recorrer todo el cuerpo
    de agua, se detiene al terminar la capa de distancia en la que aparece el
    primer origen: en ese momento todas las celdas a esa distancia o menos ya
    tienen su distancia y su siguiente paso definitivos, así que el resultado
    es el mismo que con el BFS completo (el origen más cercano y, en caso de
    empate, el primero de `fromCells`).
*/
WaterPathfinder::Route WaterPathfinder::findRouteFromAny(const Map& queryMap, const std::vector<Cell>& fromCells,const std::vector<Cell>& toCells){
    map = &queryMap;
    Route route;
    if (fromCells.empty() || toCells.empty()) return route;

    const int width = static_cast<int>(map->getWidth());
    const int height = static_cast<int>(map->getHeight());
    const std::size_t cellCount = map->getWidth() * map->getHeight();
    if (multiDist.size() != cellCount) {
        multiDist.assign(cellCount, -1);
        multiNext.assign(cellCount, -1);
        isSource.assign(cellCount, 0);
    }

    for (const Cell& from : fromCells) {
        if (isWaterCell(from)) isSource[indexOf(from)] = 1;
    }

    constexpr int NO_LIMIT = std::numeric_limits<int>::max();
    int limit = NO_LIMIT; // distancia del origen más cercano encontrado
    queue.clear();

    for (const Cell& target : toCells) {
        if (!isWaterCell(target)) continue;
        const int index = indexOf(target);
        if (multiDist[index] != -1) continue;
        multiDist[index] = 0;
        queue.push_back(index);
        if (isSource[index]) limit = 0;
    }

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int current = queue[head];
        if (multiDist[current] >= limit) break;

        const int x = current % width;
        const int y = current / width;
        for (int i = 0; i < 4; ++i) {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
            if (!map->getCell(static_cast<std::size_t>(nx), static_cast<std::size_t>(ny)).isWater) continue;

            const int neighbor = ny * width + nx;
            if (multiDist[neighbor] != -1) continue;

            multiDist[neighbor] = multiDist[current] + 1;
            multiNext[neighbor] = current;
            queue.push_back(neighbor);
            if (isSource[neighbor] && limit == NO_LIMIT) limit = multiDist[neighbor];
        }
    }

    // El origen más cercano; en caso de empate, el primero de fromCells
    int bestSource = -1;
    for (const Cell& from : fromCells) {
        if (!isWaterCell(from)) continue;
        const int index = indexOf(from);
        if (multiDist[index] < 0) continue;
        if (bestSource == -1 || multiDist[index] < multiDist[bestSource]) bestSource = index;
    }

    if (bestSource >= 0) {
        route.exists = true;
        route.distance = multiDist[bestSource];

        for (int current = bestSource; current != -1; current = multiNext[current]) {
            route.path.push_back({current % width, current / width});
            if (multiDist[current] == 0) break;
        }

        route.boatOnRoute = true;

        if (multiDist[bestSource] > 0) {
            const int nextIndex = multiNext[bestSource];
            if (nextIndex >= 0) {
                route.hasNextStep = true;
                route.nextStep = {nextIndex % width, nextIndex / width};
            }
        }
    }

    // Deja los buffers limpios solo en las celdas tocadas
    for (int index : queue) {
        multiDist[index] = -1;
        multiNext[index] = -1;
    }
    for (const Cell& from : fromCells) {
        if (isWaterCell(from)) isSource[indexOf(from)] = 0;
    }

    return route;
}
