#pragma once
#include "ecs/components/game/Boat.hpp"
#include "ecs/components/game/NavalAssault.hpp"
#include <vector>

// Barcos en navegación y desembarcos en curso.
struct Fleet {
    std::vector<Boat> boats;
    std::vector<NavalAssault> assaults;
};
