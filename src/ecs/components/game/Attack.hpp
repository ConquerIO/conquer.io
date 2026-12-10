#pragma once
#include "ecs/components/game/Target.hpp"
#include <cstddef>

// Ataque terrestre en curso de una nación.
struct Attack {
    Target target;
    std::size_t fuel = 0;        // tropas comprometidas en el ataque
    std::size_t resistance = 1;  // coste en tropas de cada celda conquistada
    float expand_timer = 0.0f;   // cadencia de las oleadas de expansión
};
