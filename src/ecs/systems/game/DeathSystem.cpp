#include "ecs/systems/game/DeathSystem.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/Events.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/systems/game/BoatSystem.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include "services/Logger.hpp"

namespace death_system {

void update(entt::registry& registry)
{
    MatchState& state = registry.ctx().get<MatchState>();
    const entt::entity player = state.player;

    if (!state.game_over && nation::cellCount(registry, player) == 0) {
        Logger::info("El jugador tiene 0 píxeles, terminando partida...");
        state.game_over = true;
        enqueueEvent(registry, MatchEnded{MatchEnded::Result::Defeat, entt::null});
    }

    for (entt::entity dead : nation::ordered(registry))
    {
        if (dead == player || registry.get<Territory>(dead).cells != 0) continue;

        registry.ctx().get<AllianceManager>().removeEntity(dead);

        // Quien le estuviera atacando recupera su combustible.
        for (auto [other, attack] : registry.view<Attack>().each()) {
            if (other != dead && attack.target.getEntity() == dead) {
                combat::endAttack(registry, other);
            }
        }

        if (state.winner == dead) {
            state.winner = entt::null;
        }

        boat_system::forgetNation(registry, dead);
        enqueueEvent(registry, NationEliminated{dead, registry.get<NationInfo>(dead).name});
        registry.destroy(dead);
    }
}

} // namespace death_system
