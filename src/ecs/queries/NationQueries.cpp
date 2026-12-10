#include "ecs/queries/NationQueries.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/resources/MatchState.hpp"
#include <algorithm>
#include <cmath>

namespace
{
    // Constantes para el cálculo de los puntos e interés.
    constexpr float INITIAL_TROOPS = 500.0f;
    constexpr float INITIAL_INTEREST = 0.07f;
    constexpr float TROOPS_PER_PIXEL = 150.0f;

    // Constantes para resistencias.
    constexpr std::size_t LAND_RESISTANCE = 1;
    constexpr double ENEMY_RESISTANCE_FACTOR = 1.5;
}

namespace nation {

std::vector<entt::entity> ordered(const entt::registry& registry)
{
    std::vector<entt::entity> result;
    auto view = registry.view<const NationIndex>();
    result.reserve(view.size());
    for (entt::entity entity : view) result.push_back(entity);

    std::sort(result.begin(), result.end(), [&registry](entt::entity a, entt::entity b) {
        return registry.get<NationIndex>(a).value < registry.get<NationIndex>(b).value;
    });
    return result;
}

entt::entity player(const entt::registry& registry)
{
    return registry.ctx().get<MatchState>().player;
}

bool alive(const entt::registry& registry, entt::entity entity)
{
    return entity != entt::null && registry.valid(entity) && registry.all_of<NationIndex>(entity);
}

std::size_t cellCount(const entt::registry& registry, entt::entity entity)
{
    if (!alive(registry, entity)) return 0;
    return registry.get<Territory>(entity).cells;
}

std::size_t troops(const entt::registry& registry, entt::entity entity)
{
    if (!alive(registry, entity)) return 0;
    return registry.get<Troops>(entity).value;
}

float calculateTroopLimit(float pixels)
{
    return pixels * TROOPS_PER_PIXEL;
}

float calculateInterest(float troops, float pixels)
{
    const float limit = calculateTroopLimit(pixels);

    // Si el límite es menor o igual a las tropas iniciales
    if (limit <= INITIAL_TROOPS) {
        return 0.0f;
    }

    // Si es superior al límite no se puede crecer
    if (troops >= limit) {
        return 0.0f;
    }

    const float result = INITIAL_INTEREST * ((limit - troops) / (limit - INITIAL_TROOPS));
    return std::max(0.0f, result);
}

float interest(const entt::registry& registry, entt::entity entity)
{
    return calculateInterest(static_cast<float>(troops(registry, entity)),
                             static_cast<float>(cellCount(registry, entity)));
}

float troopLimit(const entt::registry& registry, entt::entity entity)
{
    return calculateTroopLimit(static_cast<float>(cellCount(registry, entity)));
}

// La resistencia escala según avanza la partida (densidad de tropas del defensor).
std::size_t attackResistance(const entt::registry& registry, const Target& target)
{
    const entt::entity defender = target.getEntity();
    if (!target.isEnemy() || !alive(registry, defender)) {
        return LAND_RESISTANCE;
    }

    const std::size_t cells = std::max<std::size_t>(1, cellCount(registry, defender));

    // Densidad de tropas por celda
    const double density = static_cast<double>(troops(registry, defender)) / static_cast<double>(cells);

    // La densidad redondeada pero aplicándole el factor
    const double raw = std::ceil(density * ENEMY_RESISTANCE_FACTOR);

    return std::max<std::size_t>(LAND_RESISTANCE, static_cast<std::size_t>(raw));
}

std::size_t landCellCount(const Map& map)
{
    std::size_t land = 0;
    for (const TerritoryCell& cell : map.getCells()) {
        if (!cell.isWater) ++land;
    }
    return land;
}

} // namespace nation
