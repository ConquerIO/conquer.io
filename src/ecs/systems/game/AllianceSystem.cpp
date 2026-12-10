#include "ecs/systems/game/AllianceSystem.hpp"
#include "config/GameConfig.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/resources/Random.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include <limits>

namespace alliance_system {

namespace {
float roll01(entt::registry& registry)
{
    return registry.ctx().get<Random>().uniform01();
}
}

void update(entt::registry& registry)
{
    AllianceManager& alliances = registry.ctx().get<AllianceManager>();
    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    const float now = registry.ctx().get<MatchState>().time;
    const entt::entity player = nation::player(registry);

    alliances.update(now);

    alliances.forEachPending([&](const AllianceManager::RequestSlot& request) {
        if (request.from == entt::null || request.to == entt::null) return;
        if (request.to == player) return;           // el jugador responde desde la UI
        if (now < request.respondAt) return;

        const entt::entity from = request.from;
        const entt::entity to = request.to;

        // Comprueba quién realiza la petición y, si está permitido, acepta con probabilidad
        const bool allowed = from == player ? tuning.allow_player_alliances : tuning.allow_bot_alliances;
        const bool accepted = allowed && roll01(registry) < tuning.alliance_accept_chance;

        if (accepted) alliances.accept(to, from, now);
        else alliances.reject(to, from, now);

        // Se avisa al jugador
        if (from == player) {
            combat::pushAllianceEvent(registry,
                accepted ? AllianceEvent::Type::Accepted : AllianceEvent::Type::Rejected, to);
        }
    });
}

void tryBotAlliance(entt::registry& registry, entt::entity bot)
{
    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    if (!tuning.allow_player_alliances && !tuning.allow_bot_alliances) return;

    const entt::entity target = territory::randomNeighbor(registry, bot, true);
    if (target == entt::null) return;

    // En fácil/muy fácil un bot puede pedir alianza al jugador pero no entre bots
    const bool isPlayer = target == nation::player(registry);
    if (isPlayer && !tuning.allow_player_alliances) return;
    if (!isPlayer && !tuning.allow_bot_alliances) return;

    AllianceManager& alliances = registry.ctx().get<AllianceManager>();
    const float now = registry.ctx().get<MatchState>().time;
    if (!alliances.canRequest(bot, target, now)) return;

    // Probabilidad de iniciar la solicitud (depende de la dificultad)
    if (roll01(registry) > tuning.alliance_request_chance) return;

    // Espera de 0,75 a 2 s
    const float respondDelay = 0.75f + roll01(registry) * 1.25f;
    alliances.sendRequest(bot, target, now, now + respondDelay);
}

void tryBotDonation(entt::registry& registry, entt::entity bot)
{
    const BotTuning& tuning = registry.ctx().get<BotTuning>();
    if (!tuning.allow_bot_donations) return;
    if (!registry.get<Attack>(bot).target.isNone()) return; // no dona mientras ataca

    const AllianceManager& alliances = registry.ctx().get<AllianceManager>();
    const entt::entity player = nation::player(registry);

    // Se queda con el aliado (bot) con menos tropas
    entt::entity receiver = entt::null;
    std::size_t bestTroops = std::numeric_limits<std::size_t>::max();
    for (entt::entity candidate : nation::ordered(registry)) {
        if (candidate == bot || candidate == player) continue;
        if (!alliances.areAllied(bot, candidate)) continue;

        const std::size_t troops = registry.get<Troops>(candidate).value;
        if (troops < bestTroops) {
            bestTroops = troops;
            receiver = candidate;
        }
    }

    if (receiver == entt::null) return;

    Troops& donor = registry.get<Troops>(bot);
    const std::size_t available = donor.value;
    if (available <= 1) return;

    // Elige un porcentaje entre min y max para donar (en extremo 10-15 %)
    const float ratio = tuning.min_donation_ratio
        + roll01(registry) * (tuning.max_donation_ratio - tuning.min_donation_ratio);

    std::size_t amount = static_cast<std::size_t>(static_cast<float>(available) * ratio);
    if (amount == 0) amount = 1;
    if (amount >= available) amount = available - 1;

    donor.value = available - amount;
    registry.get<Troops>(receiver).value += amount;
}

} // namespace alliance_system
