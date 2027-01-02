#include "ecs/factories/BoatFactory.hpp"
#include "ecs/components/game/Boat.hpp"
#include <utility>

namespace boat_factory {

entt::entity createBoat(entt::registry& registry, entt::entity owner, std::vector<Vector2> path,
                        const Target& target, unsigned long troops)
{
    const entt::entity boat = registry.create();
    registry.emplace<Boat>(boat, owner, target, troops);
    registry.emplace<Position>(boat, path.empty() ? Vector2{0.0f, 0.0f} : path.front());
    const std::size_t next = path.empty() ? 0 : 1;
    registry.emplace<Waypoints>(boat, std::move(path), next);
    return boat;
}

} // namespace boat_factory
