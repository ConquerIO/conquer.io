#pragma once
#include "config/GameConfig.hpp"
#include <raylib.h>
#include <entt/entt.hpp>
#include <string>

namespace nation_factory {

// Crea la nación del jugador (NationIndex 0) y la registra en MatchState.
entt::entity createPlayer(entt::registry& registry, const std::string& name, Color color, std::size_t troops);

// Crea un bot con nombre y color aleatorios.
entt::entity createBot(entt::registry& registry, std::size_t index, std::size_t troops, const BotTuning& tuning);

// Crea el jugador y `config.numero_bots` bots.
void createAll(entt::registry& registry, const std::string& playerName, Color playerColor,
               const GameConfig& config, const BotTuning& tuning);

} // namespace nation_factory
