#pragma once
#include "config/GameConfig.hpp"
#include "ecs/components/game/BotBrain.hpp"
#include "ecs/resources/Random.hpp"
#include <entt/entt.hpp>

namespace bot_ai_system {

// Decisiones de los bots: alianzas, donaciones, elección de objetivo y expansión.
void update(entt::registry& registry, float deltaTime);

// Reinicia los temporizadores de la IA con valores aleatorios según la dificultad.
void resetBrain(BotBrain& brain, const BotTuning& tuning, Random& random);

} // namespace bot_ai_system
