#pragma once
#include "match/Entity.hpp"

struct TerritoryCell
{
    Entity* owner = nullptr;
    bool isWater;
};
