#pragma once
#include <raylib.h>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>

// Componentes de una nación (jugador o bot).

struct NationInfo {
    std::string name;
    Color color;
};

// Índice estable de la nación en la partida: 0 = jugador, 1..n = bots.
struct NationIndex {
    std::size_t value = 0;
};

struct Troops {
    std::size_t value = 500;
};

// Número de celdas que posee (se mantiene de forma incremental).
struct Territory {
    std::size_t cells = 0;
};

// Celdas propias que tocan tierra neutral o enemiga.
struct Frontier {
    std::vector<std::pair<int, int>> cells;
};

// Celdas de agua vecinas del territorio (índice de celda -> nº de celdas propias
// adyacentes). Se mantiene de forma incremental en ownership::transferCell para
// no recorrer todo el mapa en cada consulta de barcos.
struct Coast {
    std::unordered_map<int, std::uint8_t> water;
};

// Celdas de la nación en cada masa de tierra (id de región de MapTopology ->
// nº de celdas). Se mantiene en ownership::transferCell.
struct RegionPresence {
    std::unordered_map<int, int> cells;
};

// Forma del territorio: caja que lo contiene y sumas de coordenadas para el
// centroide (lo usan las etiquetas del HUD). Se mantiene en
// ownership::transferCell con el número de celdas por fila y columna, para
// poder encoger la caja sin recorrer el mapa.
struct TerritoryShape {
    std::vector<int> rowCells;    // celdas propias en cada fila
    std::vector<int> columnCells; // celdas propias en cada columna
    std::int64_t columnSum = 0;
    std::int64_t rowSum = 0;
    int cells = 0;
    int minColumn = std::numeric_limits<int>::max();
    int maxColumn = std::numeric_limits<int>::min();
    int minRow = std::numeric_limits<int>::max();
    int maxRow = std::numeric_limits<int>::min();
};

// Etiqueta de la nación controlada por el jugador humano.
struct PlayerControlled {};
