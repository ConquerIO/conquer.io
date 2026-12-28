#pragma once
#include "ecs/components/game/Target.hpp"
#include <cstddef>
#include <utility>
#include <vector>

// Componente de un desembarco en curso: las tropas de un barco que ha llegado a la costa.
struct NavalAssault {
    entt::entity owner = entt::null;
    Target target;
    std::vector<std::pair<int, int>> frontier;
    std::size_t fuel = 0;
    std::size_t resistance = 1;
    float timer = 0.0f;
    std::pair<int, int> landing{-1, -1};
};
