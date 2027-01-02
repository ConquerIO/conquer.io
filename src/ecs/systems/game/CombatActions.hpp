#pragma once
#include "ecs/components/game/Attack.hpp"
#include "ecs/resources/Events.hpp"
#include <entt/entt.hpp>

// Acciones de combate compartidas por los sistemas y la interfaz.
namespace combat {

float maxAttackRatio(const entt::registry& registry);

// Fija el objetivo y compromete `ratio` de las tropas (máx. 99 %) como combustible.
void beginAttack(entt::registry& registry, entt::entity entity, const Target& target, float ratio);

// Devuelve al territorio el combustible no gastado y limpia el objetivo.
void endAttack(entt::registry& registry, entt::entity entity);

// Avanza el temporizador de expansión; true cuando toca una oleada.
bool consumeExpandTick(Attack& attack, float deltaTime, float interval);

// Rompe la alianza entre atacante y víctima (si la hay) y avisa al jugador si está implicado.
void breakAllianceOnAttack(entt::registry& registry, entt::entity attacker, entt::entity victim);

// Encola un AllianceEvent sobre `other` para la interfaz.
void pushAllianceEvent(entt::registry& registry, AllianceEvent::Type type, entt::entity other);

} // namespace combat
