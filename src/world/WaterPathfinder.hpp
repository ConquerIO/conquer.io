#pragma once

#include "world/Map.hpp"
#include <cstddef>
#include <utility>
#include <vector>

/* 
    Busca caminos que solo atraviesan celdas de agua.
    El BFS se hace desde el destino Q, de modo que el vector `next` da
    directamente el siguiente paso hacia Q desde cualquier celda alcanzable.
*/ 
class WaterPathfinder {
public:
    using Cell = std::pair<int, int>;

    struct Route {
        bool exists = false;
        bool boatOnRoute = false;
        bool hasNextStep = false;
        Cell nextStep{-1, -1};
        int distance = -1;
        std::vector<Cell> path; // Celdas P -> Q, incluidos ambos extremos.
    };

    explicit WaterPathfinder(const Map& map);

    Route findRoute(Cell from, Cell to, Cell boat);
    Route findRouteFromAny(const std::vector<Cell>& fromCells, const std::vector<Cell>& toCells);

    // Llamar si el mapa se regenera (por ejemplo, en Game::reset()).
    void invalidate();

private:
    const Map& map;
    Cell cachedTo{-1, -1};
    std::vector<int> dist;
    std::vector<int> next;

    bool buildDistanceField(Cell to);
    bool buildDistanceFieldMulti(const std::vector<Cell>& targets);
    bool isWaterCell(Cell cell) const;
    int indexOf(Cell cell) const;
};
