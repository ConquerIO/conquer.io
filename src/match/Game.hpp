#pragma once

#include "match/Bot.hpp"
#include "match/Player.hpp"
#include "match/Boat.hpp"
#include "world/TerritoryCell.hpp"
#include "match/AllianceManager.hpp"
#include "match/Target.hpp"
#include "world/Map.hpp"
#include "config/GameConfig.hpp"
#include "world/WaterPathfinder.hpp"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

using namespace std;

enum class GamePhase {
    SPAWN,
    PLAYING
};

class Game{
public:
    Game(std::string playerName, Color playerColor, const GameConfig &config);
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    //para que se pueda ver la traza de alianzas que haces y mostrarla luego
    struct AllianceEvent {
        enum class Type { Accepted, Rejected, Broken };
        Type type;
        std::string otherName;
    };

    void update(float deltaTime);
    void reset();
    void setPlayerTarget(const Target& target, float ratio);
    void cancelPlayerAttack();

    //para avisar al jugador
    void takeAllianceEvents(std::vector<AllianceEvent>& out) {
        out.swap(alliance_events);
        alliance_events.clear();
    }

    Player* getPlayer() const { return (Player*)entities[0];}
    const Map& getMap() const { return map; }
    float getTime() const { return game_time; }
    bool isOver() const { return game_over; }
    Entity* getWinner() const { return winner; }
    std::vector<Entity*> getEntities() const {return entities;}

    //intervalo de ticks
    static constexpr float TICK_INTERVAL = 1.0f;

    float getTickTimer() const {
        return tick_timer;
    }
    float getInterest(Entity* owner) const;
    float getTroopLimit(Entity* owner) const;
    std::size_t getTerritoryCells(Entity* owner) const;
    std::size_t getLandCellCount() const;
    unsigned getMapGeneration() const { return map_generation; }
    unsigned getMapVersion() const { return map_version; }
    void takeChangedCells(std::vector<std::size_t>& out) { out.swap(changed_cells); changed_cells.clear(); }

    void setSpawnPreview(int targetIndex);
    GamePhase getPhase() const { return current_phase; }
    float getSpawnTimer() const { return spawn_timer; }
    int getSpawnPreview() const { return player_spawn_preview; }
    
    AllianceManager& getAlliances() { 
        return alliances; 
    }
    const AllianceManager& getAlliances() const { 
        return alliances; 
    }

    void tryBotAlliance(Bot* bot);
    bool entityTouchesWater(const Entity* entity) const;

    // Camino por agua entre dos entidades. `boatRoute` coloca el barco en la
    // primera celda de agua de la entidad de origen.
    WaterPathfinder::Route boatRoute(const Entity* from, const Entity* to);
    bool canTravelByWater(const Entity* from, const Entity* to);
    WaterPathfinder::Route waterRoute(WaterPathfinder::Cell from,
                                      WaterPathfinder::Cell to,
                                      WaterPathfinder::Cell boat);

    bool spawnBoat(Entity* owner, Entity* destination, unsigned long troops);
    bool canBoatToNeutral(Entity* owner, int x, int y);
    bool isNeutralLandReachableByLand(Entity* owner, int x, int y) const;
    bool spawnBoatToNeutral(Entity* owner, int x, int y,
                            unsigned long troops);
    const std::vector<std::unique_ptr<Boat>>& getBoats() const { return boats; }

private:
    struct NavalAssault {
        Entity* owner = nullptr;
        Target target;
        std::vector<std::pair<int, int>> frontier;
        std::size_t fuel = 0;
        std::size_t resistance = 1;
        float timer = 0.0f;
        WaterPathfinder::Cell landing{-1, -1};
    };

    struct BotAttackDecision {
        Target target;
        Entity* boat_target = nullptr;
        int neutral_x = -1;
        int neutral_y = -1;
    };

    struct NeutralLandInfo {
        bool valid = false;
        bool touchesOwner = false;
        std::vector<WaterPathfinder::Cell> waterCells;
    };

    void createEntities(string playerName, Color playerColor);
    void resetEntities(string playerName, Color playerColor);
    void spawnEntity(Entity* entity, int x, int y);
    bool expandTerritory(Entity* owner);
    std::size_t computeAttackResistance(const Target& target) const;
    bool isFrontierCell(int x, int y, Entity* owner) const;
    bool entityWaterNeighbor(const Entity* entity, WaterPathfinder::Cell& out) const;
    void collectWaterNeighbors(const Entity* entity,std::vector<WaterPathfinder::Cell>& out) const;
    NeutralLandInfo analyzeNeutralLand(const Entity* owner,
                                       int x, int y) const;
    void rebuildFrontier(Entity* owner);
    void addExposedFrontier(Entity* victim, int x, int y);
    BotAttackDecision chooseBotTarget(Entity* owner);
    Entity* findBotBoatTarget(Entity* owner);
    bool hasNeutralFrontier(Entity* owner) const;
    bool isNeutralIslandClaimed(const std::vector<WaterPathfinder::Cell>& waterCells) const;
    bool findBotNeutralBoatTarget(Entity* owner, int& x, int& y);
    Entity* randomNeighborEntity(Entity* owner, bool avoidAllies) const;
    std::size_t getPlayerPixels(Entity* owner) const;
    float getPlayerTroops(Entity* owner) const;
    float calculateInterest(float troops, float pixels) const;
    float calculateTroopLimit(float pixels) const;
    void updateTroopGrowth(Entity* owner);
    void updateBoats(float deltaTime);
    void decayBoatTroops();
    void startNavalAssault(const Boat& boat);
    bool expandNavalAssault(NavalAssault& assault);
    void updateNavalAssaults(float deltaTime);
    void tryBotDonation(Bot* bot);
    Entity* findCoordinatedTarget(Entity* owner) const;

    void placePlayerAndStart();
    void placeBots();
    
    GamePhase current_phase;
    float spawn_timer;
    int player_spawn_preview;
    
    std::vector<Entity*> entities;
    std::vector<std::unique_ptr<Boat>> boats;
    std::vector<NavalAssault> naval_assaults;
    Map map;
    WaterPathfinder water_pathfinder;
    float game_time;
    bool game_over;
    //Este es para controlar el tema de los ticks de crecimiento
    float tick_timer;
    Entity* winner;

    GameConfig config;
    BotTuning tuning;

    AllianceManager alliances;
    std::vector<AllianceEvent> alliance_events;

    void pushAllianceEvent(AllianceEvent::Type type, Entity* other);

    std::vector<std::size_t> changed_cells;
    unsigned map_version = 0;
    unsigned map_generation = 0;
#ifdef CONQUER_VERIFY_COUNTS
    void verifyCellCounts() const;
#endif
};
