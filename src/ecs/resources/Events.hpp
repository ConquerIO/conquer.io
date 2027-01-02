#pragma once
#include <entt/entt.hpp>
#include <string>

/*
    Eventos de la partida. Los sistemas los encolan en el entt::dispatcher que
    vive en registry.ctx() y Match::update los entrega al final de cada frame
    a quien se haya suscrito (la interfaz, el panel de debug...).
*/

// Aviso al jugador sobre sus alianzas.
struct AllianceEvent {
    enum class Type { Accepted, Rejected, Broken };
    Type type;
    std::string otherName;
};

struct RecommendationEvent {
    enum class Type { Accepted, Rejected, Invalid };
    Type type;
    std::string botName;
    std::string targetName;
};

// Una nación ha perdido todo su territorio y sale de la partida.
struct NationEliminated {
    entt::entity nation = entt::null; // ya destruida al entregarse el evento
    std::string name;
};

// La partida ha terminado: el jugador ha perdido o una nación ha ganado.
struct MatchEnded {
    enum class Result { Defeat, Victory };
    Result result;
    entt::entity winner = entt::null;
};

// Encola un evento para entregarlo al final del frame.
template <typename Event>
void enqueueEvent(entt::registry& registry, Event event)
{
    registry.ctx().get<entt::dispatcher>().enqueue(std::move(event));
}
