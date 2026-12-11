#pragma once
#include "ecs/components/game/Target.hpp"
#include <raylib.h>
#include <entt/entt.hpp>
#include <vector>

namespace boat_factory {

// Crea un barco que parte del primer punto de `path` hacia el último.
entt::entity createBoat(entt::registry& registry, entt::entity owner, std::vector<Vector2> path,
                        const Target& target, unsigned long troops);

} // namespace boat_factory
