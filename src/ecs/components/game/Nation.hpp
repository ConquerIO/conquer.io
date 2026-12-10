#pragma once
#include <raylib.h>
#include <cstddef>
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

// Etiqueta de la nación controlada por el jugador humano.
struct PlayerControlled {};
