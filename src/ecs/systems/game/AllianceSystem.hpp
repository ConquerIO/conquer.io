#pragma once
#include <entt/entt.hpp>

namespace alliance_system {

// Caduca solicitudes y hace que los bots respondan a las que reciben.
void update(entt::registry& registry);

// Un bot intenta pedir alianza a un vecino (según la dificultad).
void tryBotAlliance(entt::registry& registry, entt::entity bot);

// Un bot dona parte de sus tropas al aliado más débil (solo en extremo).
void tryBotDonation(entt::registry& registry, entt::entity bot);

} // namespace alliance_system
