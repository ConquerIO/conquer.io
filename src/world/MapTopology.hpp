#pragma once
#include "world/Map.hpp"
#include <cstddef>
#include <vector>

/*
    Topología del mapa: masas de tierra conexas (regiones) y cuerpos de agua
    conexos. La parte estática se calcula una vez al cargar el mapa (la tierra
    y el agua no cambian durante la partida); las celdas neutrales de cada
    región se mantienen en ownership::transferCell. Permite responder sin
    recorrer el mapa si dos costas comparten agua o qué islas siguen libres.
*/
struct MapTopology {
    struct Region {
        std::vector<int> cells;      // celdas de tierra de la región (por índice)
        std::vector<int> coastWater; // celdas de agua vecinas de la región (por índice)
        int neutralCells = 0;        // celdas aún sin dueño
    };

    int width = 0;
    std::vector<int> landRegion; // por celda: id de región, -1 en agua
    std::vector<int> waterBody;  // por celda: id del cuerpo de agua, -1 en tierra
    std::vector<Region> regions;

    // Recalcula todo a partir del mapa (todas las celdas de tierra se cuentan
    // como neutrales: llamar antes de colocar las naciones).
    void build(const Map& map);

    int regionAt(int x, int y) const { return landRegion[static_cast<std::size_t>(y) * width + x]; }
    int waterBodyAt(int index) const { return waterBody[static_cast<std::size_t>(index)]; }
};
