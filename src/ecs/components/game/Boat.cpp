#include "ecs/components/game/Boat.hpp"
#include <cmath>
#include <utility>

Boat::Boat(entt::entity owner, std::vector<Vector2> path, Target assault_target,
           unsigned long troops)
    : owner(owner),
      assault_target(assault_target),
      position(path.empty() ? Vector2{0.0f, 0.0f} : path.front()),
      target(path.empty() ? Vector2{0.0f, 0.0f} : path.back()),
      troops(troops),
      waypoints(std::move(path))
{
    if (!waypoints.empty()) {
        nextWaypoint = 1;
    }
}

void Boat::setTroops(unsigned long troops) {
    this->troops = troops;
}

void Boat::decayTroops() {
    troops = static_cast<unsigned long>(
        (static_cast<unsigned long long>(troops) * 99ULL) / 100ULL);
}

void Boat::update(float deltaTime) {
    if (hasArrived() || deltaTime <= 0.0f) return;

    float remaining = SPEED * deltaTime;

    while (remaining > 0.0f && !hasArrived()) {
        const Vector2 waypoint = waypoints[nextWaypoint];
        const float dx = waypoint.x - position.x;
        const float dy = waypoint.y - position.y;
        const float distance = std::sqrt(dx * dx + dy * dy);

        if (distance <= remaining) {
            position = waypoint;
            remaining -= distance;
            ++nextWaypoint;
        } else {
            position.x += dx / distance * remaining;
            position.y += dy / distance * remaining;
            remaining = 0.0f;
        }
    }
}
