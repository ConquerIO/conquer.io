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

    Route findRoute(const Map& map, Cell from, Cell to, Cell boat);
    Route findRouteFromAny(const Map& map, const std::vector<Cell>& fromCells, const std::vector<Cell>& toCells);

    // Llamar si el mapa se regenera (por ejemplo, en Match::reset()).
    void invalidate();

private:
    const Map* map = nullptr; // mapa de la consulta en curso
    Cell cachedTo{-1, -1};
    std::vector<int> dist;
    std::vector<int> next;

    // Búsquedas desde varios orígenes: buffers persistentes (-1 = sin visitar)
    // que se limpian solo en las celdas tocadas, para no reiniciar todo el mapa.
    std::vector<int> multiDist;
    std::vector<int> multiNext;
    std::vector<unsigned char> isSource;
    std::vector<int> queue;

    bool buildDistanceField(Cell to);
    bool isWaterCell(Cell cell) const;
    int indexOf(Cell cell) const;
};
