#pragma once
#include "Entity.hpp"
#include <cstddef>
#include <utility>
#include <vector>

class Boat {
public:
    Boat(const Entity* owner, std::vector<Vector2> path, unsigned long troops = 0);

    const Entity* getOwner() const { return owner; }
    Vector2 getPosition() const { return position; }
    const Vector2 getTarget() const { return target; }
    unsigned long getTroops() const { return troops; }
    void setTroops(unsigned long);
    void decayTroops();

    void update(float deltaTime);
    bool hasArrived() const { return nextWaypoint >= waypoints.size(); }

    static constexpr float SPEED = 4.0f;

private:
    const Entity* owner;
    Vector2 position;
    Vector2 target;
    unsigned long troops;
    std::vector<Vector2> waypoints;
    std::size_t nextWaypoint = 0;
};
