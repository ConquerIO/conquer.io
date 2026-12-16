#pragma once
#include <entt/entt.hpp>

namespace spawn_system {

// Fase de elección de base: cuenta atrás y colocación del jugador al terminar.
void update(entt::registry& registry, float deltaTime);

// Conquista el bloque 3x3 de tierra libre alrededor de (x, y).
void spawnNation(entt::registry& registry, entt::entity entity, int x, int y);

// Reparte los bots por el mapa (Poisson Disk Sampling por rechazo).
void placeBots(entt::registry& registry);

// Coloca al jugador donde eligió o en una celda libre aleatoria.
void placePlayer(entt::registry& registry);

// Celda elegida por el jugador durante la fase de spawn.
void setPreview(entt::registry& registry, int targetIndex);

} // namespace spawn_system
