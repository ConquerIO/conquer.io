#include "ecs/systems/game/CombatActions.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/MatchState.hpp"
#include <algorithm>

namespace combat {

float maxAttackRatio(const entt::registry& registry){
    const MatchState& state = registry.ctx().get<MatchState>();
    return state.time < ATTACK_CAP_DURATION ? ATTACK_CAP_RATIO : 1.0f;
}

void beginAttack(entt::registry& registry, entt::entity entity, const Target& target, float ratio)
{
    Attack& attack = registry.get<Attack>(entity);
    Troops& troops = registry.get<Troops>(entity);

    attack.target = target;

    if (ratio < 0.0f) ratio = 0.0f;
    ratio = std::min(ratio, maxAttackRatio(registry));
    if (ratio > 0.99f) ratio = 0.99f;

    // Tropas totales en el momento de lanzar el ataque (antes de comprometer).
    const std::size_t total = troops.value;
    const std::size_t committed = static_cast<std::size_t>(static_cast<float>(total) * ratio);
    attack.fuel += committed;
    troops.value -= committed;

    attack.resistance = std::max<std::size_t>(1, nation::attackResistance(registry, target));
}

void endAttack(entt::registry& registry, entt::entity entity)
{
    Attack& attack = registry.get<Attack>(entity);
    registry.get<Troops>(entity).value += attack.fuel;
    attack.fuel = 0;
    attack.target = Target::none();
    attack.expand_timer = 0.0f;
}

bool consumeExpandTick(Attack& attack, float deltaTime, float interval)
{
    attack.expand_timer += deltaTime;
    if (attack.expand_timer < interval) return false;

    // Conserva el tiempo sobrante para mantener el intervalo estable entre frames.
    attack.expand_timer -= interval;
    return true;
}

void breakAllianceOnAttack(entt::registry& registry, entt::entity attacker, entt::entity victim)
{
    AllianceManager& alliances = registry.ctx().get<AllianceManager>();
    if (victim == entt::null || !alliances.areAllied(attacker, victim)) return;

    const entt::entity player = nation::player(registry);
    if (attacker == player) {
        pushAllianceEvent(registry, AllianceEvent::Type::Broken, victim);
    } else if (victim == player) {
        pushAllianceEvent(registry, AllianceEvent::Type::Broken, attacker);
    }

    alliances.breakAlliance(attacker, victim);
}

void pushAllianceEvent(entt::registry& registry, AllianceEvent::Type type, entt::entity other)
{
    if (!nation::alive(registry, other)) return;
    enqueueEvent(registry, AllianceEvent{type, registry.get<NationInfo>(other).name});
}

} // namespace combat
