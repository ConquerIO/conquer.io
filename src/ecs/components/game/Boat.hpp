#pragma once
#include "ecs/components/game/Target.hpp"
#include <raylib.h>
#include <cstddef>
#include <vector>

class Boat {
public:
    Boat(entt::entity owner, std::vector<Vector2> path, Target assault_target,
         unsigned long troops = 0);
    entt::entity getOwner() const { return owner; }
    const Target& getAssaultTarget() const { return assault_target; }
    Vector2 getPosition() const { return position; }
    const Vector2 getTarget() const { return target; }
    unsigned long getTroops() const { return troops; }
    void setTroops(unsigned long);
    void decayTroops();

    void update(float deltaTime);
    bool hasArrived() const { return nextWaypoint >= waypoints.size(); }

    static constexpr float SPEED = 4.0f;
private:
    entt::entity owner;
    Target assault_target;
    Vector2 position;
    Vector2 target;
    unsigned long troops;
    std::vector<Vector2> waypoints;
    std::size_t nextWaypoint = 0;
};
