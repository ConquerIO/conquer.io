#include "ecs/systems/game/BotAISystem.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/queries/WaterQueries.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/systems/game/AllianceSystem.hpp"
#include "ecs/systems/game/BoatSystem.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include "ecs/systems/game/ExpansionSystem.hpp"
#include <algorithm>
#include <cstdlib>

using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace bot_ai_system {

namespace {

// Valor aleatorio uniforme en [min, max].
float randomRange(float min, float max)
{
    const float t = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    return min + t * (max - min);
}

float roll01()
{
    return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
}

struct Decision {
    Target target;
    entt::entity boat_target = entt::null;
    int neutral_x = -1;
    int neutral_y = -1;
};

// ---- Temporizadores de la IA ------------------------------------------------

bool shouldStartAttack(BotBrain& brain, Attack& attack, const BotTuning& tuning, float deltaTime)
{
    brain.attack_decision_timer += deltaTime;
    if (brain.attack_decision_timer < brain.next_attack_delay) return false;

    brain.attack_decision_timer = 0.0f;
    brain.next_attack_delay = randomRange(tuning.attack_delay_min, tuning.attack_delay_max);
    brain.attack_ratio = randomRange(tuning.min_attack_ratio, tuning.max_attack_ratio);
    attack.expand_timer = 0.0f;
    return true;
}

bool shouldRequestAlliance(BotBrain& brain, const BotTuning& tuning, float deltaTime)
{
    if (!tuning.allow_player_alliances && !tuning.allow_bot_alliances) return false;

    brain.alliance_timer -= deltaTime;
    if (brain.alliance_timer > 0.0f) return false;

    brain.alliance_timer = randomRange(tuning.alliance_request_interval_min,
                                       tuning.alliance_request_interval_max);
    return true;
}

bool shouldDonate(BotBrain& brain, const BotTuning& tuning, float deltaTime)
{
    if (!tuning.allow_bot_donations) return false;

    brain.donation_timer -= deltaTime;
    if (brain.donation_timer > 0.0f) return false;

    brain.donation_timer = randomRange(tuning.donation_interval_min, tuning.donation_interval_max);
    return true;
}

bool shouldTryNavalDiversion(BotBrain& brain, const BotTuning& tuning)
{
    if (tuning.naval_diversion_interval <= 0) return false;
    if (--brain.attacks_until_naval > 0) return false;

    brain.attacks_until_naval = tuning.naval_diversion_interval;
    return true;
}

// ---- Elección de objetivo ---------------------------------------------------

entt::entity findBoatTarget(entt::registry& registry, entt::entity owner)
{
    const AllianceManager& alliances = registry.ctx().get<AllianceManager>();

    std::vector<entt::entity> candidates;
    for (entt::entity entity : nation::ordered(registry)) {
        if (entity == owner) continue;
        if (registry.get<Territory>(entity).cells == 0) continue;
        if (alliances.areAllied(owner, entity)) continue;
        candidates.push_back(entity);
    }

    if (candidates.empty()) return entt::null;

    constexpr int MAX_BOAT_CHECKS = 6;
    const int checks = std::min<int>(MAX_BOAT_CHECKS, static_cast<int>(candidates.size()));
    const std::size_t start = static_cast<std::size_t>(std::rand()) % candidates.size();

    for (int i = 0; i < checks; ++i) {
        const entt::entity candidate = candidates[(start + static_cast<std::size_t>(i)) % candidates.size()];
        if (water::canTravelByWater(registry, owner, candidate)) {
            return candidate;
        }
    }

    return entt::null;
}

bool findNeutralBoatTarget(entt::registry& registry, entt::entity owner, int& outX, int& outY)
{
    outX = -1;
    outY = -1;

    const Map& map = registry.ctx().get<Map>();

    std::vector<WaterPathfinder::Cell> fromWater;
    water::collectWaterNeighbors(map, owner, fromWater);
    if (fromWater.empty()) return false;

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());
    const std::size_t cellCount = map.getWidth() * map.getHeight();

    std::vector<unsigned char> visited(cellCount, 0);
    const std::size_t startOffset = static_cast<std::size_t>(std::rand()) % cellCount;

    constexpr int MAX_ROUTE_CHECKS = 8;
    int routeChecks = 0;

    for (std::size_t offset = 0; offset < cellCount; ++offset) {
        const std::size_t index = (startOffset + offset) % cellCount;
        if (visited[index]) continue;

        const int startX = static_cast<int>(index % map.getWidth());
        const int startY = static_cast<int>(index / map.getWidth());
        if (map.getCell(startX, startY).isWater) {
            visited[index] = 1;
            continue;
        }

        std::vector<int> queue;
        queue.push_back(static_cast<int>(index));
        visited[index] = 1;

        bool touchesOwner = false;
        bool hasNeutral = false;
        int neutralX = -1;
        int neutralY = -1;
        std::vector<WaterPathfinder::Cell> waterCells;

        for (std::size_t head = 0; head < queue.size(); ++head) {
            const int current = queue[head];
            const int cx = current % width;
            const int cy = current / width;
            const TerritoryCell& cell = map.getCell(cx, cy);

            if (cell.owner == owner) touchesOwner = true;

            if (cell.owner == entt::null && !hasNeutral) {
                hasNeutral = true;
                neutralX = cx;
                neutralY = cy;
            }

            for (int i = 0; i < 4; ++i) {
                const int nx = cx + NEIGHBOR_X[i];
                const int ny = cy + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;

                if (map.getCell(nx, ny).isWater) {
                    if (cell.owner == entt::null) {
                        const WaterPathfinder::Cell water{nx, ny};
                        if (std::find(waterCells.begin(), waterCells.end(), water) == waterCells.end()) {
                            waterCells.push_back(water);
                        }
                    }
                    continue;
                }

                const std::size_t neighborIndex = static_cast<std::size_t>(ny) * map.getWidth()
                    + static_cast<std::size_t>(nx);
                if (visited[neighborIndex]) continue;

                visited[neighborIndex] = 1;
                queue.push_back(static_cast<int>(neighborIndex));
            }
        }

        if (touchesOwner || !hasNeutral || waterCells.empty()) continue;
        if (boat_system::isNeutralIslandClaimed(registry, waterCells)) continue;
        if (++routeChecks > MAX_ROUTE_CHECKS) return false;

        const WaterPathfinder::Route route =
            registry.ctx().get<WaterPathfinder>().findRouteFromAny(map, fromWater, waterCells);
        if (route.exists) {
            outX = neutralX;
            outY = neutralY;
            return true;
        }
    }

    return false;
}

Decision chooseTarget(entt::registry& registry, entt::entity owner)
{
    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    BotBrain& brain = registry.get<BotBrain>(owner);
    Decision decision;

    if (shouldTryNavalDiversion(brain, tuning)) {
        if (findNeutralBoatTarget(registry, owner, decision.neutral_x, decision.neutral_y)) {
            return decision;
        }

        const entt::entity boatEnemy = findBoatTarget(registry, owner);
        if (boatEnemy != entt::null) {
            decision.boat_target = boatEnemy;
            return decision;
        }
    }

    if (territory::hasNeutralFrontier(registry.ctx().get<Map>(), registry.get<Frontier>(owner).cells)) {
        decision.target = Target::land();
        return decision;
    }

    if (findNeutralBoatTarget(registry, owner, decision.neutral_x, decision.neutral_y)) {
        return decision;
    }

    if (tuning.coordinated_attacks && roll01() < tuning.coordination_chance) {
        const entt::entity shared = territory::findCoordinatedTarget(registry, owner);
        if (shared != entt::null) {
            decision.target = Target::enemy(shared);
            return decision;
        }
    }

    const entt::entity landEnemy = territory::randomNeighbor(registry, owner, true);
    if (landEnemy != entt::null) {
        decision.target = Target::enemy(landEnemy);
        return decision;
    }

    if (tuning.allow_bot_alliances && roll01() < tuning.betrayal_chance) {
        const entt::entity ally = territory::randomNeighbor(registry, owner, false);
        if (ally != entt::null) {
            decision.target = Target::enemy(ally);
            return decision;
        }
    }

    const entt::entity boatEnemy = findBoatTarget(registry, owner);
    if (boatEnemy != entt::null) {
        decision.boat_target = boatEnemy;
        return decision;
    }

    decision.target = Target::land();
    return decision;
}

// Tropas que embarca un bot: su ratio de ataque, al menos 1 y sin vaciar el territorio.
std::size_t boatTroops(const entt::registry& registry, entt::entity bot)
{
    const std::size_t available = registry.get<Troops>(bot).value;
    if (available < 2) return 0;

    std::size_t troops = static_cast<std::size_t>(
        static_cast<float>(available) * registry.get<BotBrain>(bot).attack_ratio);
    troops = std::max<std::size_t>(1, troops);
    if (troops >= available) troops = available - 1;
    return troops;
}

void startAttack(entt::registry& registry, entt::entity bot)
{
    const Decision decision = chooseTarget(registry, bot);
    const float ratio = registry.get<BotBrain>(bot).attack_ratio;

    if (decision.boat_target != entt::null || decision.neutral_x >= 0) {
        const std::size_t troops = boatTroops(registry, bot);
        if (troops > 0) {
            const bool launched = decision.boat_target != entt::null
                ? boat_system::spawnBoat(registry, bot, decision.boat_target, troops)
                : boat_system::spawnBoatToNeutral(registry, bot, decision.neutral_x, decision.neutral_y, troops);
            if (launched) return;
        }

        // Si no se ha podido embarcar, se expande por tierra.
        combat::beginAttack(registry, bot, Target::land(), ratio);
        return;
    }

    // Al atacar a un aliado se rompe la alianza.
    combat::breakAllianceOnAttack(registry, bot, decision.target.getEntity());
    combat::beginAttack(registry, bot, decision.target, ratio);
}

}

void resetBrain(BotBrain& brain, const BotTuning& tuning)
{
    brain.attack_decision_timer = 0.0f;
    brain.next_attack_delay = randomRange(tuning.first_attack_delay_min, tuning.first_attack_delay_max);
    brain.attack_ratio = randomRange(tuning.min_attack_ratio, tuning.max_attack_ratio);
    brain.alliance_timer = randomRange(tuning.alliance_request_interval_min,
                                       tuning.alliance_request_interval_max);
    brain.donation_timer = tuning.allow_bot_donations
        ? randomRange(tuning.donation_interval_min, tuning.donation_interval_max)
        : 0.0f;
    brain.attacks_until_naval = tuning.naval_diversion_interval;
}

void update(entt::registry& registry, float deltaTime)
{
    const BotTuning& tuning = registry.ctx().get<BotTuning>();

    for (entt::entity bot : nation::ordered(registry))
    {
        if (!registry.all_of<BotBrain>(bot)) continue;

        BotBrain& brain = registry.get<BotBrain>(bot);
        if (shouldRequestAlliance(brain, tuning, deltaTime)) {
            alliance_system::tryBotAlliance(registry, bot);
        }
        if (shouldDonate(brain, tuning, deltaTime)) {
            alliance_system::tryBotDonation(registry, bot);
        }

        Attack& attack = registry.get<Attack>(bot);
        if (attack.target.isNone())
        {
            if (shouldStartAttack(brain, attack, tuning, deltaTime)) {
                startAttack(registry, bot);
            }
        }
        else if (combat::consumeExpandTick(attack, deltaTime, ATTACK_INTERVAL)
                 && !expansion_system::expand(registry, bot))
        {
            combat::endAttack(registry, bot);
        }
    }
}

} // namespace bot_ai_system
