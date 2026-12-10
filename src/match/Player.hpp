#pragma once

#include "world/TerritoryCell.hpp"
#include <raylib.h>
#include <string>
#include "match/Entity.hpp"

class Player: public Entity
{
public:
    Player(std::string name, Color color);

    void cancelAttack();
    bool shouldAttack(float deltaTime, float interval);

private:
    float attack_timer;
};
