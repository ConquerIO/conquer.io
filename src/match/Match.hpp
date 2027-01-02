#pragma once

#include "config/GameConfig.hpp"
#include "ecs/components/game/Attack.hpp"
#include "ecs/components/game/Boat.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/resources/AllianceManager.hpp"
#include "ecs/resources/Events.hpp"
#include "ecs/resources/MatchState.hpp"
#include "world/Map.hpp"
#include <raylib.h>
#include <entt/entt.hpp>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

/*
    Partida en curso. Es la dueña del entt::registry (naciones como entidades y
    recursos globales en registry.ctx()) y ejecuta los sistemas en orden.
    Expone además la API que usa la interfaz (MainGameState, DebugOverlay).
*/
class Match {
public:
    static constexpr float TICK_INTERVAL = ::TICK_INTERVAL;

    Match(std::string playerName, Color playerColor, const GameConfig& config);
    Match(const Match&) = delete;
    Match& operator=(const Match&) = delete;

    void update(float deltaTime);
    void reset();

    // ---- Acciones del jugador ----
    void setPlayerTarget(const Target& target, float ratio);
    void cancelPlayerAttack();
    void setSpawnPreview(int targetIndex);
    bool spawnBoat(entt::entity owner, entt::entity destination, unsigned long troops);
    bool spawnBoatToNeutral(entt::entity owner, int x, int y, unsigned long troops);

    // Eventos de la partida (AllianceEvent, NationEliminated, MatchEnded).
    // Se entregan a los suscriptores al final de cada update().
    entt::dispatcher& events();
    void takeChangedCells(std::vector<std::size_t>& out);

    // ---- Estado de la partida ----
    entt::entity getPlayer() const;
    const Map& getMap() const;
    float getTime() const;
    bool isOver() const;
    entt::entity getWinner() const;
    GamePhase getPhase() const;
    float getSpawnTimer() const;
    int getSpawnPreview() const;
    float getTickTimer() const;
    unsigned getMapGeneration() const;
    unsigned getMapVersion() const;
    std::size_t getLandCellCount() const;

    // Naciones vivas, ordenadas por índice (jugador primero).
    std::vector<entt::entity> getNations() const;

    AllianceManager& getAlliances();
    const AllianceManager& getAlliances() const;

    // ---- Consultas sobre naciones ----
    const NationInfo& info(entt::entity nation) const;
    std::size_t troops(entt::entity nation) const;
    void setTroops(entt::entity nation, std::size_t value);
    std::size_t cellCount(entt::entity nation) const;
    const std::vector<std::pair<int, int>>& frontier(entt::entity nation) const;
    const Attack& attack(entt::entity nation) const;
    float getInterest(entt::entity nation) const;
    float getTroopLimit(entt::entity nation) const;

    bool canTravelByWater(entt::entity from, entt::entity to);
    bool canBoatToNeutral(entt::entity owner, int x, int y);
    bool isNeutralLandReachableByLand(entt::entity owner, int x, int y) const;

    bool isAlliedBot(entt::entity entity) const;
    bool canRecommendAttack(entt::entity bot, entt::entity target) const;
    bool recommendAttack(entt::entity bot, entt::entity target);

    entt::registry& registry() { return reg; }
    const entt::registry& registry() const { return reg; }

    float maxAttackRatio() const;

private:
    entt::registry reg;
    GameConfig config;
    std::string player_name;
    Color player_color;

    Map loadMap();
    // Siembra el generador de la partida (semilla fija de --seed o aleatoria).
    void seedRandom();
#ifdef CONQUER_VERIFY_COUNTS
    void verifyCellCounts() const;
#endif
};
