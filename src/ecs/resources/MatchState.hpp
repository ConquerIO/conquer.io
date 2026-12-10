#pragma once
#include <entt/entt.hpp>
#include <cstddef>
#include <string>
#include <vector>

// Recursos globales de la partida (viven en registry.ctx()).

enum class GamePhase {
    SPAWN,
    PLAYING
};

// Intervalo de los ticks de crecimiento de tropas.
constexpr float TICK_INTERVAL = 1.0f;
// Cadencia de las oleadas de expansión de un ataque.
constexpr float ATTACK_INTERVAL = 0.12f;
// Duración de la fase de elección de base.
constexpr float SPAWN_DURATION = 13.0f;

struct MatchState {
    GamePhase phase = GamePhase::SPAWN;
    float spawn_timer = SPAWN_DURATION;
    int spawn_preview = -1;
    float time = 0.0f;
    float tick_timer = 0.0f;
    bool game_over = false;
    entt::entity winner = entt::null;
    entt::entity player = entt::null;
};

// Celdas del mapa modificadas desde el último render.
struct MapChanges {
    std::vector<std::size_t> cells;
    unsigned version = 0;
    unsigned generation = 0;
};

// Aviso al jugador sobre sus alianzas.
struct AllianceEvent {
    enum class Type { Accepted, Rejected, Broken };
    Type type;
    std::string otherName;
};

struct AllianceEventQueue {
    std::vector<AllianceEvent> events;
};
