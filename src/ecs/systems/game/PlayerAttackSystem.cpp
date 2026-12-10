#include "ecs/systems/game/PlayerAttackSystem.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include "ecs/systems/game/ExpansionSystem.hpp"

namespace player_attack_system {

void update(entt::registry& registry, float deltaTime)
{
    auto view = registry.view<PlayerControlled, Attack>();
    for (entt::entity player : view)
    {
        Attack& attack = view.get<Attack>(player);
        if (attack.target.isNone()) continue;

        if (combat::consumeExpandTick(attack, deltaTime, ATTACK_INTERVAL)
            && !expansion_system::expand(registry, player))
        {
            combat::endAttack(registry, player);
        }
    }
}

} // namespace player_attack_system
