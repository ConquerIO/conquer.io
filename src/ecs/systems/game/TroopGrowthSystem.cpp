#include "ecs/systems/game/TroopGrowthSystem.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/systems/game/BoatSystem.hpp"

namespace troop_growth_system {

namespace {
void grow(Troops& troops, const Territory& territory)
{
    const float pixels = static_cast<float>(territory.cells);
    const float currentTroops = static_cast<float>(troops.value);
    const float interest = nation::calculateInterest(currentTroops, pixels);

    const double newTroops = currentTroops < 1.0f ? 1.0 : currentTroops * (1.0 + interest);
    troops.value = static_cast<std::size_t>(newTroops);
}
}

void update(entt::registry& registry, float deltaTime)
{
    MatchState& state = registry.ctx().get<MatchState>();
    state.tick_timer += deltaTime;

    while (state.tick_timer >= TICK_INTERVAL)
    {
        state.tick_timer -= TICK_INTERVAL;

        registry.view<Troops, const Territory>().each(grow);
        boat_system::decay(registry);
    }
}

} // namespace troop_growth_system
