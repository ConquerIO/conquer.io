#include "ecs/systems/game/VictorySystem.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/resources/Events.hpp"
#include "ecs/resources/MatchState.hpp"
#include "services/Logger.hpp"

namespace victory_system {

void update(entt::registry& registry)
{
    MatchState& state = registry.ctx().get<MatchState>();
    if (state.winner != entt::null) return;

    entt::entity candidate = entt::null;
    for (auto [entity, territory] : registry.view<const Territory>().each())
    {
        if (territory.cells == 0) continue;
        if (candidate != entt::null) return; // hay más de una nación viva
        candidate = entity;
    }

    if (candidate != entt::null) {
        state.winner = candidate;
        enqueueEvent(registry, MatchEnded{MatchEnded::Result::Victory, candidate});
        Logger::info("Una entidad ha ganado la partida");
    }
}

} // namespace victory_system
