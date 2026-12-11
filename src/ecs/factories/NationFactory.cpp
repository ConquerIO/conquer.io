#include "ecs/factories/NationFactory.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/BotBrain.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/resources/Random.hpp"
#include "world/Map.hpp"
#include "ecs/systems/game/BotAISystem.hpp"

namespace nation_factory {

namespace {
entt::entity createNation(entt::registry& registry, std::string name, Color color,
                          std::size_t index, std::size_t troops)
{
    const entt::entity entity = registry.create();
    registry.emplace<NationInfo>(entity, std::move(name), color);
    registry.emplace<NationIndex>(entity, index);
    registry.emplace<Troops>(entity, troops);
    registry.emplace<Territory>(entity);
    registry.emplace<Frontier>(entity);
    registry.emplace<Coast>(entity);
    registry.emplace<RegionPresence>(entity);

    const Map& map = registry.ctx().get<Map>();
    TerritoryShape& shape = registry.emplace<TerritoryShape>(entity);
    shape.rowCells.assign(map.getHeight(), 0);
    shape.columnCells.assign(map.getWidth(), 0);
    registry.emplace<Attack>(entity);
    return entity;
}
}

entt::entity createPlayer(entt::registry& registry, const std::string& name, Color color, std::size_t troops)
{
    // El jugador siempre es el índice 0
    const entt::entity player = createNation(registry, name, color, 0, troops);
    registry.emplace<PlayerControlled>(player);
    registry.ctx().get<MatchState>().player = player;
    return player;
}

entt::entity createBot(entt::registry& registry, std::size_t index, std::size_t troops, const BotTuning& tuning)
{
    Random& random = registry.ctx().get<Random>();
    std::string name = "bot_" + std::to_string(random.intRange(100, 999));
    const Color color = {
        static_cast<unsigned char>(random.intRange(50, 230)),
        static_cast<unsigned char>(random.intRange(50, 230)),
        static_cast<unsigned char>(random.intRange(50, 230)),
        255
    };

    const entt::entity bot = createNation(registry, std::move(name), color, index, troops);
    bot_ai_system::resetBrain(registry.emplace<BotBrain>(bot), tuning, random);
    return bot;
}

void createAll(entt::registry& registry, const std::string& playerName, Color playerColor,
               const GameConfig& config, const BotTuning& tuning)
{
    createPlayer(registry, playerName, playerColor, config.initial_troops);
    for (std::size_t i = 0; i < config.numero_bots; ++i) {
        createBot(registry, i + 1, config.bot_troops, tuning);
    }
}

} // namespace nation_factory
