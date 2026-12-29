#include "ecs/systems/game/BotAISystem.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/queries/WaterQueries.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/Events.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/resources/Random.hpp"
#include "world/MapTopology.hpp"
#include "ecs/systems/game/AllianceSystem.hpp"
#include "ecs/systems/game/BoatSystem.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include "ecs/systems/game/ExpansionSystem.hpp"
#include <algorithm>

using territory::NEIGHBOR_X;
using territory::NEIGHBOR_Y;

namespace bot_ai_system {

namespace {


struct Decision {
    Target target;
    entt::entity boat_target = entt::null;
    int neutral_x = -1;
    int neutral_y = -1;
};

// ---- Temporizadores de la IA ------------------------------------------------

bool shouldStartAttack(BotBrain& brain, Attack& attack, const BotTuning& tuning, Random& random, float deltaTime)
{
    brain.attack_decision_timer += deltaTime;
    if (brain.attack_decision_timer < brain.next_attack_delay) return false;

    brain.attack_decision_timer = 0.0f;
    brain.next_attack_delay = random.range(tuning.attack_delay_min, tuning.attack_delay_max);
    brain.attack_ratio = random.range(tuning.min_attack_ratio, tuning.max_attack_ratio);
    attack.expand_timer = 0.0f;
    return true;
}

bool shouldRequestAlliance(BotBrain& brain, const BotTuning& tuning, Random& random, float deltaTime)
{
    if (!tuning.allow_player_alliances && !tuning.allow_bot_alliances) return false;

    brain.alliance_timer -= deltaTime;
    if (brain.alliance_timer > 0.0f) return false;

    brain.alliance_timer = random.range(tuning.alliance_request_interval_min,
                                       tuning.alliance_request_interval_max);
    return true;
}

bool shouldDonate(BotBrain& brain, const BotTuning& tuning, Random& random, float deltaTime)
{
    if (!tuning.allow_bot_donations) return false;

    brain.donation_timer -= deltaTime;
    if (brain.donation_timer > 0.0f) return false;

    brain.donation_timer = random.range(tuning.donation_interval_min, tuning.donation_interval_max);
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
    const std::size_t start = registry.ctx().get<Random>().index(candidates.size());

    for (int i = 0; i < checks; ++i) {
        const entt::entity candidate = candidates[(start + static_cast<std::size_t>(i)) % candidates.size()];
        if (water::canTravelByWater(registry, owner, candidate)) {
            return candidate;
        }
    }

    return entt::null;
}

// Isla con tierra neutral a la que el bot puede llegar en barco. Recorre las
// regiones de MapTopology (no las celdas del mapa) empezando por una al azar.
bool findNeutralBoatTarget(entt::registry& registry, entt::entity owner, int& outX, int& outY)
{
    outX = -1;
    outY = -1;

    const MapTopology& topology = registry.ctx().get<MapTopology>();
    const Coast& coast = registry.get<Coast>(owner);
    if (coast.water.empty() || topology.regions.empty()) return false;

    // Cuerpos de agua a los que da la costa del bot
    std::vector<int> bodies;
    for (const auto& [water, count] : coast.water) {
        const int body = topology.waterBodyAt(water);
        if (std::find(bodies.begin(), bodies.end(), body) == bodies.end()) bodies.push_back(body);
    }

    const auto& presence = registry.get<RegionPresence>(owner).cells;
    const std::size_t regionCount = topology.regions.size();
    const std::size_t start = registry.ctx().get<Random>().index(regionCount);
    std::vector<WaterPathfinder::Cell> waterCells;

    for (std::size_t offset = 0; offset < regionCount; ++offset) {
        const int region = static_cast<int>((start + offset) % regionCount);
        const MapTopology::Region& info = topology.regions[static_cast<std::size_t>(region)];

        if (info.neutralCells == 0 || presence.count(region) > 0) continue;

        water::neutralCoast(registry, region, waterCells);
        if (waterCells.empty()) continue;
        if (boat_system::isNeutralIslandClaimed(registry, waterCells)) continue;

        // Si algún punto de desembarco está en un agua que toca el bot, hay ruta
        const bool reachable = std::any_of(waterCells.begin(), waterCells.end(), [&](const WaterPathfinder::Cell& cell) {
            const int body = topology.waterBodyAt(cell.second * topology.width + cell.first);
            return std::find(bodies.begin(), bodies.end(), body) != bodies.end();
        });
        if (!reachable) continue;

        // Primera celda neutral de la isla como objetivo
        const Map& map = registry.ctx().get<Map>();
        for (int cell : info.cells) {
            if (map.getCellFromIndex(cell).owner == entt::null) {
                outX = cell % topology.width;
                outY = cell / topology.width;
                return true;
            }
        }
    }

    return false;
}

bool tryUseRecommendation(entt::registry& registry, entt::entity bot, Decision& decision){
    BotBrain& brain = registry.get<BotBrain>(bot);
    const entt::entity target = brain.recommended_target;
    if (target == entt::null){
        return false;
    }

    const std::string targetName = brain.recommended_target_name;
    brain.recommended_target = entt::null;
    brain.recommended_target_name.clear();

    const AllianceManager& alliances = registry.ctx().get<AllianceManager>();
    const entt::entity player = nation::player(registry);
    if (!alliances.areAllied(player, bot)) {
        return false;
    }

    const bool targetAlive = nation::alive(registry, target) && nation::cellCount(registry, target) > 0;
    const bool validTarget = targetAlive && target != bot && target != player && !alliances.areAllied(bot, target);
    const bool landBorder = validTarget && territory::hasLandBorder(registry, bot, target);
    const bool waterRoute = validTarget && !landBorder && water::canTravelByWater(registry, bot, target);

    const std::string botName = registry.get<NationInfo>(bot).name;
    if (!validTarget || (!landBorder && !waterRoute)) {
        enqueueEvent(registry, RecommendationEvent{RecommendationEvent::Type::Invalid, botName, targetName});
        return false;
    }

    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    Random& random = registry.ctx().get<Random>();
    if (random.uniform01() > tuning.recommendation_accept_chance) {
        enqueueEvent(registry, RecommendationEvent{RecommendationEvent::Type::Rejected, botName, targetName});
        return false;
    }

    if (landBorder) {
        decision.target = Target::enemy(target);
    } 
    else {
        decision.boat_target = target;
    }
    enqueueEvent(registry, RecommendationEvent{RecommendationEvent::Type::Accepted, botName, targetName});
    return true;
}

Decision chooseTarget(entt::registry& registry, entt::entity owner)
{
    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    Random& random = registry.ctx().get<Random>();
    BotBrain& brain = registry.get<BotBrain>(owner);
    Decision decision;

    if (tryUseRecommendation(registry, owner, decision)) {
        return decision;
    }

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

    if (tuning.coordinated_attacks && random.uniform01() < tuning.coordination_chance) {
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

    if (tuning.allow_bot_alliances && random.uniform01() < tuning.betrayal_chance) {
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

    const float ratio = std::min(registry.get<BotBrain>(bot).attack_ratio,combat::maxAttackRatio(registry));
    std::size_t troops = static_cast<std::size_t>(static_cast<float>(available) * ratio);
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

void resetBrain(BotBrain& brain, const BotTuning& tuning, Random& random)
{
    brain.attack_decision_timer = 0.0f;
    brain.next_attack_delay = random.range(tuning.first_attack_delay_min, tuning.first_attack_delay_max);
    brain.attack_ratio = random.range(tuning.min_attack_ratio, tuning.max_attack_ratio);
    brain.alliance_timer = random.range(tuning.alliance_request_interval_min,
                                       tuning.alliance_request_interval_max);
    brain.donation_timer = tuning.allow_bot_donations
        ? random.range(tuning.donation_interval_min, tuning.donation_interval_max)
        : 0.0f;
    brain.attacks_until_naval = tuning.naval_diversion_interval;
    brain.recommended_target = entt::null;
    brain.recommended_target_name.clear();
}

void update(entt::registry& registry, float deltaTime)
{
    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    Random& random = registry.ctx().get<Random>();

    for (entt::entity bot : nation::ordered(registry))
    {
        if (!registry.all_of<BotBrain>(bot)) continue;

        BotBrain& brain = registry.get<BotBrain>(bot);
        if (shouldRequestAlliance(brain, tuning, random, deltaTime)) {
            alliance_system::tryBotAlliance(registry, bot);
        }
        if (shouldDonate(brain, tuning, random, deltaTime)) {
            alliance_system::tryBotDonation(registry, bot);
        }

        Attack& attack = registry.get<Attack>(bot);
        if (attack.target.isNone())
        {
            if (shouldStartAttack(brain, attack, tuning, random, deltaTime)) {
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
