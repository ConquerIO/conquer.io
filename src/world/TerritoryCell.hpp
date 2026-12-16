#pragma once
#include <entt/entt.hpp>

struct TerritoryCell
{
    entt::entity owner = entt::null; // entt::null = tierra neutral
    bool isWater;
};
