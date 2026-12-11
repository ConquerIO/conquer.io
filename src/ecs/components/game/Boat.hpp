#pragma once
#include "ecs/components/game/Target.hpp"
#include <raylib.h>
#include <cstddef>
#include <vector>

// Componentes de un barco en navegación.

// Velocidad de los barcos en celdas por segundo.
constexpr float BOAT_SPEED = 4.0f;

struct Boat {
    entt::entity owner = entt::null;
    Target assault_target;     // nación enemiga o tierra neutral
    unsigned long troops = 0;  // tropas embarcadas (su propio combustible)
};

struct Position {
    Vector2 value{0.0f, 0.0f};
};

// Ruta por los centros de las celdas de agua; `next` es el siguiente punto.
struct Waypoints {
    std::vector<Vector2> path;
    std::size_t next = 0;

    bool arrived() const { return next >= path.size(); }
    Vector2 destination() const { return path.empty() ? Vector2{0.0f, 0.0f} : path.back(); }
};
