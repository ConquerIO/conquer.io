#include "match/Game.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <iostream>
#include "services/Logger.hpp"

using namespace std;

namespace
{
    // Ritmo de crecimiento y expansión territorial.
    constexpr float ATTACK_INTERVAL = 0.12f;

    // Constantes para luego el calculo de los puntos e interes
    constexpr float INITIAL_TROOPS = 500.0f;
    constexpr float INITIAL_INTEREST = 0.07f;
    constexpr float TROOPS_PER_PIXEL = 150.0f;

    //constantes para resistencias
    constexpr std::size_t LAND_RESISTANCE = 1;
    constexpr double ENEMY_RESISTANCE_FACTOR = 1.5;

int colorDistance(Color a, Color b)
{
    const int redDifference = static_cast<int>(a.r) - b.r;
    const int greenDifference = static_cast<int>(a.g) - b.g;
    const int blueDifference = static_cast<int>(a.b) - b.b;
    return redDifference * redDifference
        + greenDifference * greenDifference
        + blueDifference * blueDifference;
}

Color contrastingColor(Color color)
{
    const Color red{235, 65, 75, 255};
    const Color cyan{45, 205, 220, 255};
    return colorDistance(color, red) > colorDistance(color, cyan) ? red : cyan;
}

bool isConquerable(const TerritoryCell& cell, const Target& target)
{
    if (cell.isWater) return false;

    if (target.isLand()) return cell.owner == nullptr;
    if (target.isEnemy()) return cell.owner == target.getEntity();
    return false;
}

// Desplazamientos de los 4 vecinos: arriba, abajo, izquierda, derecha.
constexpr int NEIGHBOR_X[4] = {0, 0, -1, 1};
constexpr int NEIGHBOR_Y[4] = {-1, 1, 0, 0};
}

Game::Game(std::string playerName, Color playerColor, const GameConfig &config):
      config(config),  
      game_time(0.0f),
      tick_timer(0.0f),
      game_over(false),
      winner(nullptr),
      map(config.map_type == MapType::MAP_FILE && !config.map_filename.empty()
          ? Map::fromImage(config.map_filename.c_str())
          : Map::generateMap(500, 500)),
      water_pathfinder(map)
{
    tuning = tuningFor(config.difficulty);
    Logger::info("Creando entidades...");
    createEntities(playerName, playerColor);
}

void Game::createEntities(std::string playerName, Color playerColor){
    auto* player = new Player(std::move(playerName), playerColor);
    player->setId(0); //el jugador siempre va a ser el ID 0
    player->setTroops(config.initial_troops);
    this->entities.push_back(player);

    for (std::size_t i=0; i<config.numero_bots; ++i){
        std::string botName = "bot_" +  std::to_string(GetRandomValue(100, 999));
        
        Color botColor = {static_cast<unsigned char>(GetRandomValue(50, 230)), static_cast<unsigned char>(GetRandomValue(50, 230)), static_cast<unsigned char>(GetRandomValue(50, 230)), 255};
        
        auto* bot = new Bot(botName, botColor, tuning);
        bot->setId(i+1);
        bot->setTroops(config.bot_troops);
        this->entities.push_back(bot);
    }
}


Game::~Game(){
    for (auto entity : entities) delete entity;
}

void Game::pushAllianceEvent(AllianceEvent::Type type, Entity* other){
    if (other == nullptr) {
        return;
    }
    alliance_events.push_back(AllianceEvent{type, other->getName()});
}

void Game::resetEntities(std::string playerName, Color playerColor){
    for (auto entity : entities) delete entity;
    this->entities.clear();
    createEntities(playerName, playerColor);
}

void Game::update(float deltaTime)
{   
    if (current_phase == GamePhase::SPAWN) {                                                                                                     
        spawn_timer -= deltaTime;                                                                                                                
        if (spawn_timer <= 0.0f) {                                                                                              
            placePlayerAndStart();     
            Logger::info("El tiempo de spawn ha terminado, comenzando partida...");                                                                                                             
            current_phase = GamePhase::PLAYING;                                                                                                  
        }                                                                                                                                        
        return;
    } 

    if (game_over) return;

    game_time += deltaTime;
    alliances.update(game_time);

    alliances.forEachPending([&](const AllianceManager::RequestSlot& request){
        if (request.from == nullptr || request.to == nullptr) {
            return;
        }
        if (request.to == getPlayer()) {
            return;
        }  
        if (game_time < request.respondAt) {
            return;
        }

        Entity* from = request.from;
        Entity* to = request.to;

        const float roll = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

        const bool allowed = request.from == getPlayer() ? tuning.allow_player_alliances : tuning.allow_bot_alliances;  //comprueba quien realiza la petiicion

        const bool accepted = allowed && roll < tuning.alliance_accept_chance; //si allowed=true luego se acepta con prababiliadad

        if (accepted){
            alliances.accept(to, from, game_time);
        }
        else{
            alliances.reject(to, from, game_time);
        }

        //se avisa al jugador
        if (from == getPlayer()){
            pushAllianceEvent(accepted ? AllianceEvent::Type::Accepted: AllianceEvent::Type::Rejected,to);
        }
    });

#ifdef CONQUER_VERIFY_COUNTS
    verifyCellCounts();
#endif

    //Aqui se ajusta es sistema de los ticks para ajustar el crecimiento
    tick_timer += deltaTime;

    const auto player = getPlayer();
    if(getPlayerPixels(player)==0){
        Logger::info("El jugador tiene 0 píxeles, terminando partida...");
        game_over = true;
    }

    for(auto it = entities.begin(); it != entities.end(); ){
        Entity* dead = *it;

        if(dead != player && getPlayerPixels(dead) == 0){
            alliances.removeEntity(dead);

            for (Entity* other : entities) {
                if (other == dead
                    || other->getTarget().getEntity() != dead) {
                    continue;
                }

                if (other == player) {
                    player->cancelAttack();
                } else {
                    other->endAttack();
                }
            }

            if (winner == dead) {
                winner = nullptr;
            }

            boats.erase(
                std::remove_if(boats.begin(), boats.end(),
                    [dead](const std::unique_ptr<Boat>& boat) {
                        if (boat->getOwner() == dead) return true;

                        const Target& target = boat->getAssaultTarget();
                        return target.isEnemy()
                            && target.getEntity() == dead;
                    }),
                boats.end());

            naval_assaults.erase(
                std::remove_if(naval_assaults.begin(), naval_assaults.end(),
                    [dead](const NavalAssault& assault) {
                        if (assault.owner == dead) return true;

                        return assault.target.isEnemy()
                            && assault.target.getEntity() == dead;
                    }),
                naval_assaults.end());

            it = entities.erase(it);
            delete dead;
        } else {
            ++it;
        }
    }

    updateBoats(deltaTime);
    updateNavalAssaults(deltaTime);

    if (winner == nullptr) {
        for (Entity* entity : entities) {
            if (getPlayerPixels(entity) == 0) continue;
            if (winner != nullptr) { winner = nullptr; break; }
            winner = entity;
        }

        if (winner != nullptr) {
            Logger::info("Una entidad ha ganado la partida");
        }
    }

    while(tick_timer>=TICK_INTERVAL){
        tick_timer-=TICK_INTERVAL;

        for(auto entity: entities) updateTroopGrowth(entity);
        decayBoatTroops();
    }

    if (!player->getTarget().isNone())
    {
        if (player->shouldAttack(deltaTime, ATTACK_INTERVAL)
            && !expandTerritory(player))
        {
            player->cancelAttack();
        }
    }

    for(unsigned long i = 1; i < entities.size(); ++i){
        auto* bot = static_cast<Bot*>(entities[i]);
        if (bot->shouldRequestAlliance(deltaTime)){
            tryBotAlliance(bot);
        }
        if (bot->shouldDonate(deltaTime)) {
            tryBotDonation(bot);
        }
        if (bot->getTarget().isNone())
        {
            if (bot->shouldStartAttack(deltaTime)){
                const BotAttackDecision decision = chooseBotTarget(bot);

                if (decision.boat_target != nullptr){
                    const std::size_t available = bot->getTroops();

                    if (available >= 2)
                    {
                        std::size_t troops = static_cast<std::size_t>(static_cast<float>(available) * bot->getAttackRatio());

                        troops = std::max<std::size_t>(1, troops);
                        if (troops >= available) {
                            troops = available - 1;
                        }

                        if (spawnBoat(bot, decision.boat_target, troops)) {
                            continue;
                        }
                    }

                    bot->setTarget(Target::land());
                    bot->beginAttack(bot->getAttackRatio(),computeAttackResistance(Target::land()));
                }
                else if (decision.neutral_x >= 0 && decision.neutral_y >= 0){
                    const std::size_t available = bot->getTroops();

                    if (available >= 2)
                    {
                        std::size_t troops = static_cast<std::size_t>(static_cast<float>(available) * bot->getAttackRatio());

                        troops = std::max<std::size_t>(1, troops);
                        if (troops >= available) {
                            troops = available - 1;
                        }

                        if (spawnBoatToNeutral(bot, decision.neutral_x,
                                               decision.neutral_y, troops)) {
                            continue;
                        }
                    }

                    bot->setTarget(Target::land());
                    bot->beginAttack(bot->getAttackRatio(),computeAttackResistance(Target::land()));
                }
                else{
                    const Target& target = decision.target;

                    //igual aqui, al atacar se rompe la alianza
                    if (target.isEnemy() && target.getEntity() != nullptr && alliances.areAllied(bot, target.getEntity())){
                        Entity* other = target.getEntity();
                        if (other == getPlayer()) {
                            pushAllianceEvent(AllianceEvent::Type::Broken, bot);
                        }
                        alliances.breakAlliance(bot, other);
                    }

                    bot->setTarget(target);
                    bot->beginAttack(bot->getAttackRatio(),computeAttackResistance(target));
                }
            }
        }
        else if (bot->shouldExpand(deltaTime, ATTACK_INTERVAL)
                 && !expandTerritory(bot))
        {
            bot->endAttack();
        }
    }
}

/*
    Algoritmo de expansión

    Funcionamiento: obtiene la frontera del territorio y
    la va expandiendo mientras decrementa el "attack fuel" (tropas
    destinadas al ataque) del atacante.

    Por último, recalcula la frontera para futuras expansiones.

    Esta versión es una optimización importante en cuanto a rendimiento,
    ya que no se tienen en consideración los píxeles interiores, lo que
    reduce drásticamente el costo computacional.
*/
bool Game::expandTerritory(Entity* owner)
{
    const Target& target = owner->getTarget();
    if (target.isNone()) return false;

    //si nos atacan, se chocan los dos ataques y se reduce su attack_fuel (las tropas que usa para atacar)
    //si el ataque es mutuo se reduce el attack_fuel de
    if (target.isEnemy())
    {
        Entity* enemy = target.getEntity();
        if (enemy != nullptr && enemy->getTarget().getEntity() == owner)
        {
            const std::size_t mine = owner->getAttackFuel();
            const std::size_t enemyFuel = enemy->getAttackFuel();
            enemy->setAttackFuel(enemyFuel > mine ? enemyFuel - mine : 0);
            owner->setAttackFuel(0);
            return false;
        }
    }

    const std::size_t fuel = owner->getAttackFuel();
    if (fuel == 0) return false;

    std::vector<std::pair<int, int>>& frontier = owner->getFrontier();
    if (frontier.empty())
    {
        rebuildFrontier(owner);
        if (frontier.empty()) return false;
    }

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    std::vector<std::pair<int, int>> captured;
    std::vector<Entity*> previousOwners;
    std::size_t spent = 0;
    const std::size_t resistence= owner->getAttackResistence();

    for (const std::pair<int, int>& cell : frontier)
    {
        if (spent + resistence > fuel) break;
        const int x = cell.first;
        const int y = cell.second;
        if (map.getCell(x, y).owner != owner) continue;

        for (int i = 0; i < 4 && spent + resistence <= fuel; ++i)
        {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            TerritoryCell& neighbor = map.getCell(nx, ny);
            if (!isConquerable(neighbor, target)) continue;

            Entity* previous = neighbor.owner;
            previousOwners.push_back(previous);
            if (previous != nullptr) previous->removeCell();
            neighbor.owner = owner;
            owner->addCell();
            changed_cells.push_back(static_cast<std::size_t>(ny) * columns + nx);
            captured.emplace_back(nx, ny);
            spent+=resistence;
        }
    }

    if (captured.empty()) return false;
    ++map_version;

    owner->setAttackFuel(fuel - spent);

    std::vector<std::pair<int, int>> nextFrontier;
    nextFrontier.reserve(frontier.size() + captured.size());
    for (const std::pair<int, int>& cell : frontier)
    {
        if (isFrontierCell(cell.first, cell.second, owner))
            nextFrontier.push_back(cell);
    }
    for (const std::pair<int, int>& cell : captured)
    {
        if (isFrontierCell(cell.first, cell.second, owner))
            nextFrontier.push_back(cell);
    }
    frontier.swap(nextFrontier);

    for (std::size_t i = 0; i < captured.size(); ++i)
    {
        Entity* victim = previousOwners[i];
        if (victim == nullptr || victim == owner) continue;
        addExposedFrontier(victim, captured[i].first, captured[i].second);
    }

    return true;
}

bool Game::isFrontierCell(int x, int y, Entity* owner) const
{
    const TerritoryCell& cell = map.getCell(x, y);
    if (cell.isWater || cell.owner != owner) return false;

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    // Es frontera si algun vecino es tierra (neutral) o territorio enemigo.
    for (int i = 0; i < 4; ++i)
    {
        const int nx = x + NEIGHBOR_X[i];
        const int ny = y + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

        const TerritoryCell& neighbor = map.getCell(nx, ny);
        if (!neighbor.isWater && neighbor.owner != owner) return true;
    }

    return false;
}

void Game::rebuildFrontier(Entity* owner)
{
    std::vector<std::pair<int, int>>& frontier = owner->getFrontier();
    frontier.clear();

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    for (int y = 0; y < rows; ++y)
    {
        for (int x = 0; x < columns; ++x)
        {
            if (isFrontierCell(x, y, owner)) frontier.emplace_back(x, y);
        }
    }
}

void Game::addExposedFrontier(Entity* victim, int x, int y)
{
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    std::vector<std::pair<int, int>>& frontier = victim->getFrontier();
    for (int i = 0; i < 4; ++i)
    {
        const int nx = x + NEIGHBOR_X[i];
        const int ny = y + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

        if (map.getCell(nx, ny).owner != victim) continue;
        if (!isFrontierCell(nx, ny, victim)) continue;

        const std::pair<int, int> neighbor{nx, ny};
        if (std::find(frontier.begin(), frontier.end(), neighbor) == frontier.end())
        {
            frontier.push_back(neighbor);
        }
    }
}

Entity* Game::randomNeighborEntity(Entity* owner, bool avoidAllies) const
{
    std::vector<Entity*> neighbors;
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (const std::pair<int, int>& cell : owner->getFrontier())
    {
        const int x = cell.first;
        const int y = cell.second;
        for (int i = 0; i < 4; ++i)
        {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            Entity* neighborOwner = map.getCell(nx, ny).owner;
            if (neighborOwner == nullptr || neighborOwner == owner) continue;

            if (std::find(neighbors.begin(), neighbors.end(), neighborOwner)
                == neighbors.end())
            {
                neighbors.push_back(neighborOwner);
            }
        }
    }

    //para que evite atacar a los aliados
    if (avoidAllies){
        neighbors.erase(std::remove_if(
                neighbors.begin(),
                neighbors.end(),
                [this, owner](Entity* candidate)
                {
                    return alliances.areAllied(owner, candidate);
                }),
            neighbors.end());
    }

    if (neighbors.empty()) return nullptr;
    return neighbors[std::rand() % neighbors.size()];
}

//devulve el enemigo al que el bot owner puede unirse para atacar
Entity* Game::findCoordinatedTarget(Entity* owner) const
{
    for (Entity* other : entities) {
        if (other == owner || other == nullptr) continue;
        if (!alliances.areAllied(owner, other)) continue;

        const Target& allyTarget = other->getTarget(); //obtiene el objetivo del otro aliado
        if (!allyTarget.isEnemy()) continue; //comprobacion de si esta atacando a otra entidad enemiga

        Entity* enemy = allyTarget.getEntity(); //obtiene al enemigo que esta atacando el otro bot
        if (enemy == nullptr || enemy == owner) continue;
        if (alliances.areAllied(owner, enemy)) { //evita a sus aliados
            continue;
        }

        for (const auto& cell : owner->getFrontier()) { //recorre la frontera
            for (int i = 0; i < 4; ++i) { //recorre cada celd de la frontera y mira sus 4 vecinos
                const int nx = cell.first + NEIGHBOR_X[i];
                const int ny = cell.second + NEIGHBOR_Y[i];

                if (nx < 0 || ny < 0 || nx >= static_cast<int>(map.getWidth()) || ny >= static_cast<int>(map.getHeight())) {
                    continue;
                }

                if (map.getCell(nx, ny).owner == enemy) {
                    return enemy;
                }
            }
        }
    }

    return nullptr;
}


Entity* Game::findBotBoatTarget(Entity* owner){
    if (owner == nullptr) {
        return nullptr;
    }

    std::vector<Entity*> candidates;
    candidates.reserve(entities.size());

    for (Entity* entity : entities) {
        if (entity == nullptr || entity == owner) {
            continue;
        }
        if (entity->getCellCount() == 0){
            continue;
        }
        if (alliances.areAllied(owner, entity)) {
            continue;
        }

        candidates.push_back(entity);
    }

    if (candidates.empty()) {
        return nullptr;
    }

    constexpr int MAX_BOAT_CHECKS = 6;
    const int checks = std::min<int>(MAX_BOAT_CHECKS,static_cast<int>(candidates.size()));

    const std::size_t start =static_cast<std::size_t>(std::rand()) % candidates.size();

    for (int i = 0; i < checks; ++i) {
        Entity* candidate = candidates[
            (start + static_cast<std::size_t>(i)) % candidates.size()
        ];

        if (canTravelByWater(owner, candidate)) {
            return candidate;
        }
    }

    return nullptr;
}

bool Game::hasNeutralFrontier(Entity* owner) const
{
    if (owner == nullptr) return false;

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (const auto& cell : owner->getFrontier()) {
        for (int i = 0; i < 4; ++i) {
            const int nx = cell.first + NEIGHBOR_X[i];
            const int ny = cell.second + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            const TerritoryCell& neighbor = map.getCell(nx, ny);
            if (!neighbor.isWater && neighbor.owner == nullptr) {
                return true;
            }
        }
    }

    return false;
}

bool Game::isNeutralIslandClaimed(const std::vector<WaterPathfinder::Cell>& waterCells) const{
    for (const auto& boat : boats) {
        if (!boat->getAssaultTarget().isLand()) {
            continue;
        }

        const Vector2 target = boat->getTarget();
        const WaterPathfinder::Cell cell{
            static_cast<int>(std::floor(target.x)),
            static_cast<int>(std::floor(target.y))
        };

        if (std::find(waterCells.begin(), waterCells.end(), cell) != waterCells.end()) {
            return true;
        }
    }

    for (const NavalAssault& assault : naval_assaults) {
        if (!assault.target.isLand()) {
            continue;
        }

        if (std::find(waterCells.begin(), waterCells.end(), assault.landing) != waterCells.end()) {
            return true;
        }
    }

    return false;
}

bool Game::findBotNeutralBoatTarget(Entity* owner, int& outX, int& outY){
    outX = -1;
    outY = -1;
    if (owner == nullptr) {
        return false;
    }

    std::vector<WaterPathfinder::Cell> fromWater;
    collectWaterNeighbors(owner, fromWater);
    if (fromWater.empty()) {
        return false;
    }

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());
    const std::size_t cellCount = map.getWidth() * map.getHeight();

    std::vector<unsigned char> visited(cellCount, 0);
    const std::size_t startOffset =static_cast<std::size_t>(std::rand()) % cellCount;

    constexpr int MAX_ROUTE_CHECKS = 8;
    int routeChecks = 0;

    for (std::size_t offset = 0; offset < cellCount; ++offset) {
        const std::size_t index = (startOffset + offset) % cellCount;
        if (visited[index]) {
            continue;
        }

        const int startX = static_cast<int>(index % map.getWidth());
        const int startY = static_cast<int>(index / map.getWidth());
        const TerritoryCell& start = map.getCell(startX, startY);

        if (start.isWater) {
            visited[index] = 1;
            continue;
        }

        std::vector<int> queue;
        queue.push_back(static_cast<int>(index));
        visited[index] = 1;

        bool touchesOwner = false;
        bool hasNeutral = false;
        int neutralX = -1;
        int neutralY = -1;
        std::vector<WaterPathfinder::Cell> waterCells;

        for (std::size_t head = 0; head < queue.size(); ++head) {
            const int current = queue[head];
            const int cx = current % width;
            const int cy = current / width;
            const TerritoryCell& cell = map.getCell(cx, cy);

            if (cell.owner == owner) {
                touchesOwner = true;
            }

            if (cell.owner == nullptr && !hasNeutral) {
                hasNeutral = true;
                neutralX = cx;
                neutralY = cy;
            }

            for (int i = 0; i < 4; ++i) {
                const int nx = cx + NEIGHBOR_X[i];
                const int ny = cy + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;

                const TerritoryCell& neighbor = map.getCell(nx, ny);

                if (neighbor.isWater) {
                    if (cell.owner == nullptr) {
                        const WaterPathfinder::Cell water{nx, ny};
                        if (std::find(waterCells.begin(), waterCells.end(), water)
                            == waterCells.end()) {
                            waterCells.push_back(water);
                        }
                    }
                    continue;
                }

                const std::size_t neighborIndex = static_cast<std::size_t>(ny) * map.getWidth()+ static_cast<std::size_t>(nx);
                if (visited[neighborIndex]) {
                    continue;
                }

                visited[neighborIndex] = 1;
                queue.push_back(static_cast<int>(neighborIndex));
            }
        }

        if (touchesOwner || !hasNeutral || waterCells.empty()) {
            continue;
        }

        if (isNeutralIslandClaimed(waterCells)) {
            continue;
        }

        if (++routeChecks > MAX_ROUTE_CHECKS) {
            return false;
        }

        const WaterPathfinder::Route route = water_pathfinder.findRouteFromAny(fromWater, waterCells);
        if (route.exists) {
            outX = neutralX;
            outY = neutralY;
            return true;
        }
    }

    return false;
}

Game::BotAttackDecision Game::chooseBotTarget(Entity* owner){
    BotAttackDecision decision;

    Bot* bot = static_cast<Bot*>(owner);
    if (bot != nullptr && bot->shouldTryNavalDiversion()) {
        int neutralX = -1;
        int neutralY = -1;

        if (findBotNeutralBoatTarget(owner, neutralX, neutralY)) {
            decision.neutral_x = neutralX;
            decision.neutral_y = neutralY;
            return decision;
        }

        Entity* boatEnemy = findBotBoatTarget(owner);
        if (boatEnemy != nullptr) {
            decision.boat_target = boatEnemy;
            return decision;
        }
    }

    if (hasNeutralFrontier(owner)) {
        decision.target = Target::land();
        return decision;
    }

    int neutralX = -1;
    int neutralY = -1;

    if (findBotNeutralBoatTarget(owner, neutralX, neutralY)) {
        decision.neutral_x = neutralX;
        decision.neutral_y = neutralY;
        return decision;
    }

    if (tuning.coordinated_attacks) {
        const float coordRoll = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

        if (coordRoll < tuning.coordination_chance) {
            Entity* shared = findCoordinatedTarget(owner);
            if (shared != nullptr) {
                decision.target = Target::enemy(shared);
                return decision;
            }
        }
    }

    Entity* landEnemy = randomNeighborEntity(owner, true);
    if (landEnemy != nullptr) {
        decision.target = Target::enemy(landEnemy);
        return decision;
    }

    if (tuning.allow_bot_alliances) {
        const float betrayRoll = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

        if (betrayRoll < tuning.betrayal_chance) {
            Entity* ally = randomNeighborEntity(owner, false);
            if (ally != nullptr) {
                decision.target = Target::enemy(ally);
                return decision;
            }
        }
    }

    Entity* boatEnemy = findBotBoatTarget(owner);
    if (boatEnemy != nullptr) {
        decision.boat_target = boatEnemy;
        return decision;
    }

    decision.target = Target::land();
    return decision;
}

std::size_t Game::getPlayerPixels(Entity* owner) const {
    // O(1): el contador se mantiene en expandTerritory y spawnEntity
    if (owner != nullptr) return owner->getCellCount();

    std::size_t pixels = 0;
    for (const TerritoryCell& cell : map.getCells()){
        if(cell.owner == owner) pixels++;
    }
    return pixels;
}

float Game::calculateTroopLimit(float pixels) const {
    return pixels*TROOPS_PER_PIXEL;
}

float Game::calculateInterest(float troops, float pixels) const{
    const float limit=calculateTroopLimit(pixels);

    //Si el limite es menor o igual
    if (limit <=INITIAL_TROOPS){
        return 0.0f;
    }

    //si es superior al limite no se puede crecer
    if (troops>=limit){
        return 0.0f;
    }

    const float interest= INITIAL_INTEREST * ((limit-troops) / (limit-INITIAL_TROOPS));

    return max(0.0f, interest);
}

void Game::updateTroopGrowth(Entity* owner){
    const float pixels=getPlayerPixels(owner);
    const float currentTroops= owner->getTroops();
    const float interest=calculateInterest(currentTroops,pixels);

    const float newTroops = currentTroops < 1.0f ? 1.0f : currentTroops * (1.0 + interest);
    owner->setTroops(newTroops);
}

void Game::spawnEntity(Entity* entity, int x, int y){
    for (int rowOffset = -1; rowOffset <= 1; ++rowOffset) {
        for (int columnOffset = -1; columnOffset <= 1; ++columnOffset) {
            int nx = x + columnOffset;
            int ny = y + rowOffset;
            
            // Comprobamos que no se salga de los límites del mapa
            if (nx >= 0 && nx < static_cast<int>(map.getWidth()) && 
                ny >= 0 && ny < static_cast<int>(map.getHeight())) 
            {
                // Solo conquistamos si la celda es tierra y no tiene dueño
                if (!map.getCell(nx, ny).isWater && map.getCell(nx, ny).owner == nullptr) {
                    map.getCell(nx, ny).owner = entity;
                    entity->addCell();
                    changed_cells.push_back(static_cast<std::size_t>(ny) * map.getWidth() + nx);
                    ++map_version;
                }
            }
        }
    }

    // La base recien colocada define la frontera inicial de la entidad.
    rebuildFrontier(entity);
}


void Game::setSpawnPreview(int targetIndex){
    // Si ya no estamos en fase de cortesía, ignoramos el clic
    if (current_phase != GamePhase::SPAWN) {
        return;
    }

    // Si el clic fue fuera de los límites del mapa, lo ignoramos
    if (targetIndex < 0 || static_cast<std::size_t>(targetIndex) >= map.getCells().size()) {
        return;
    }

    // Comprobamos qué hay en esa celda
    const TerritoryCell& cell = map.getCellFromIndex(targetIndex);
    
    // Solo permitimos elegir si es tierra firme (no agua) y no pertenece a nadie aún
    if (!cell.isWater && cell.owner == nullptr) {
        player_spawn_preview = targetIndex;
    }
}

/*
Algoritmo basado en Poisson Disk Sampling, un método que garantiza que las bases se esparzan de forma natural y orgánica por el mapa evitando que se peguen, 
pero utilizando la versión de Muestreo por Rechazo, que consiste en probar coordenadas al azar y descartar automáticamente aquellas que caigan dentro del radio 
de seguridad de otra base, reduciendo dicho radio si el mapa se llena.
*/
void Game::placeBots(){
    constexpr float MIN_BASE_DISTANCE = 6.0f;                                                                                                
    constexpr int MAX_RADIUS_REDUCTIONS = 20;                                                                                                
                                                                                                                                            
    std::vector<std::pair<int, int>> bases;                                                                                                  
                                                                                                                                            
    int landCells = 0;                                                                                                                       
    for (const auto& cell : map.getCells()) {                                                                                                
        if (!cell.isWater) landCells++;                                                                                                      
    }                                                                                                                                        
                                                                                                                                            
    float R = std::sqrt(static_cast<float>(landCells) / entities.size()) * 0.75f;                                                            
    if (R < MIN_BASE_DISTANCE) R = MIN_BASE_DISTANCE;

    // Bucle para colocar bots                                                                                                               
    for (size_t i = 1; i < entities.size(); ++i) {                                                                                           
        Entity* bot = entities[i];                                                                                                           
        bool botPlaced = false;                                                                                                              
        int reductions = 0;                                                                                                                  
                                                                                                                                                
        while (!botPlaced) {                                                                                                                 
            for (int attempt = 0; attempt < 100; ++attempt) {                                                                                
                int randomX = GetRandomValue(0, map.getWidth() - 1);                                                                         
                int randomY = GetRandomValue(0, map.getHeight() - 1);                                                                        
                                                                                                                                                
                // Tiene que caer en tierra firme                                                                                            
                if (map.getCell(randomX, randomY).isWater) continue;                                                                         
                                                                                                                                                
                bool validPosition = true;                                                                                                   
                for (const auto& base : bases) {                                                                                             
                    float dx = static_cast<float>(randomX - base.first);                                                                     
                    float dy = static_cast<float>(randomY - base.second);                                                                    
                    if (sqrt(dx * dx + dy * dy) < R) {                                                                                  
                        validPosition = false;                                                                                               
                        break;
                    }
                }

                if (validPosition) {
                    spawnEntity(bot, randomX, randomY);
                    bases.push_back({randomX, randomY});
                    botPlaced = true;
                    break;
                }
            }
            
            if (!botPlaced) {
                R *= 0.85f;
                reductions++;
                if (R < MIN_BASE_DISTANCE || reductions >= MAX_RADIUS_REDUCTIONS) {
                    cout << "Mapa saturado. Se colocaron " << i - 1 << " bots." << endl;
                    return; 
                }
            }
        }
    }
}

void Game::placePlayerAndStart(){
    int player_index = player_spawn_preview;

    if (player_index == -1) {
        // Si el jugador no ha elegido un lugar en los 10s, colocamos su base en la primera celda disponible
        do{
            player_index = GetRandomValue(0, map.getCells().size() - 1);  
        } while(map.getCellFromIndex(player_index).isWater || map.getCellFromIndex(player_index).owner != nullptr);
    }

    int player_x = player_index % map.getWidth();
    int player_y = player_index / map.getWidth();

    spawnEntity(getPlayer(), player_x, player_y);
}

void Game::reset()
{
    game_time = 0.0f;
    tick_timer=0.0;
    game_over = false;
    winner = nullptr;
    getPlayer()->cancelAttack();
    alliance_events.clear();
    changed_cells.clear();
    boats.clear();
    naval_assaults.clear();
    ++map_generation;
    ++map_version;
    if (config.map_type == MapType::MAP_FILE && !config.map_filename.empty()) {
        this->map = Map::fromImage(config.map_filename.c_str());
    } else {
        this->map = Map::generateMap(500, 500);
    }

    water_pathfinder.invalidate();

    resetEntities(getPlayer()->getName(), getPlayer()->getColor());
    alliances.reset(entities.size());

    for (size_t i = 1; i < entities.size(); ++i) {
        static_cast<Bot*>(entities[i])->reset();
    }    

    this->current_phase = GamePhase::SPAWN;
    this->spawn_timer = 13.0f;
    this->player_spawn_preview = -1;
    
    // Llamamos al algoritmo para que esparza a los bots por el mapa
    placeBots();
}

void Game::setPlayerTarget(const Target& target, float ratio)
{
    Player* player = getPlayer();
    //se rompe la alianza al atacar
    if (target.isEnemy() && target.getEntity() != nullptr&& alliances.areAllied(player, target.getEntity())){
        pushAllianceEvent(AllianceEvent::Type::Broken, target.getEntity());
        alliances.breakAlliance(player, target.getEntity());
    }
    player->setTarget(target);
    player->beginAttack(ratio,  computeAttackResistance(target));
}

void Game::cancelPlayerAttack()
{
    getPlayer()->cancelAttack();
}


//devuelve el total de pixeles
std::size_t Game::getTerritoryCells(Entity* owner) const {
    if (owner == nullptr) {
        return 0;
    }
    return getPlayerPixels(owner);
}

//devuelve el interes 
float Game::getInterest(Entity* owner) const{
    return calculateInterest(static_cast<float>(owner->getTroops()), static_cast<float>(getPlayerPixels(owner)));
}

//devuelve los limites de tropas
float Game::getTroopLimit(Entity* owner) const {
    return calculateTroopLimit(static_cast<float>(getPlayerPixels(owner)));
}

//devuelve las celdas que son tierra en el mapa 
std::size_t Game::getLandCellCount() const {
    std::size_t land = 0;
    for (const TerritoryCell& cell : map.getCells()){
        if (!cell.isWater) {
            ++land;
        }
    }
    return land;
}

//esta funcion es para que la resistencia sea escalable segun aumenta el transcurso de la partida
std::size_t Game::computeAttackResistance(const Target& target) const
{
    if (!target.isEnemy() || target.getEntity() == nullptr) {
        return LAND_RESISTANCE;
    }


    Entity* defender = target.getEntity();
    const std::size_t cells =std::max<std::size_t>(1, getTerritoryCells(defender));

    //densidad de tropas por celda
    const double density =static_cast<double>(defender->getTroops()) / static_cast<double>(cells);

    //la densidad redondeada pero aplicandole el factor
    const double raw = std::ceil(density * ENEMY_RESISTANCE_FACTOR);

    //coste del ataque 
    return std::max<std::size_t>(
        LAND_RESISTANCE,
        static_cast<std::size_t>(raw)
    );
}

void Game::tryBotAlliance(Bot* bot)
{
    if (!tuning.allow_player_alliances && !tuning.allow_bot_alliances) return;

    Entity* target = randomNeighborEntity(bot, true);
    if (target == nullptr) {
        return;
    }
    //comprueba si esta pidiendo alianza a jugador o bot (en facil/muy facil un bot puede pedir alianza al jugador pero no entre bots)
    const bool isPlayer = (target == getPlayer());
    if (isPlayer && !tuning.allow_player_alliances) return;
    if (!isPlayer && !tuning.allow_bot_alliances) return;

    if (!alliances.canRequest(bot, target, game_time)) {
        return;
    }

    //probabilidad de iniciar la solicitud, depende de la dificultad del bot (GameConfig.hpp)
    const float roll = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
    if (roll > tuning.alliance_request_chance) {
        return;
    } 
    //espera de 0,75 a 2 segs
    const float respondDelay =0.75f + static_cast<float>(std::rand())/ static_cast<float>(RAND_MAX) * 1.25f;
    alliances.sendRequest(bot,target,game_time,game_time + respondDelay);
}

void Game::tryBotDonation(Bot* bot)
{
    if (!tuning.allow_bot_donations) return;
    if (!bot->getTarget().isNone()) return; //evita donar a bots que estan atacando

    Entity* receiver = nullptr;
    std::size_t bestTroops = std::numeric_limits<std::size_t>::max();

    for (Entity* candidate : entities) { //recorre a las entidades
        if (candidate == nullptr || candidate == bot) continue;
        if (candidate == getPlayer()) continue; // solo entre bots
        if (!alliances.areAllied(bot, candidate)) continue; //solo considera aliados

        const std::size_t troops = candidate->getTroops();
        if (troops < bestTroops) { //se queda con el aliado con menos tropas
            bestTroops = troops;
            receiver = candidate;
        }
    }

    if (receiver == nullptr){
        return; //si no tiene aliados no dona
    }

    const std::size_t available = bot->getTroops(); // si solo tiene 1 o menos tropas que donar no dona
    if (available <= 1) return;

    const float t = static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);

    //elige un numero entre min y max para donar (en extremo 10-15%)
    const float ratio = tuning.min_donation_ratio + t * (tuning.max_donation_ratio - tuning.min_donation_ratio);

    std::size_t amount = static_cast<std::size_t>(static_cast<float>(available) * ratio);

    if (amount == 0) amount = 1;
    if (amount >= available) amount = available - 1;

    //se quita las tropas y se las da al receptor
    bot->setTroops(available - amount);
    receiver->setTroops(receiver->getTroops() + amount);
}

void Game::collectWaterNeighbors(const Entity* entity,std::vector<WaterPathfinder::Cell>& out) const
{
    out.clear();
    if (entity == nullptr) return;

    const int cols = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            const TerritoryCell& cell = map.getCell(x, y);
            if (cell.owner != entity) continue;

            for (int i = 0; i < 4; ++i) {
                const int nx = x + NEIGHBOR_X[i];
                const int ny = y + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= cols || ny >= rows) continue;

                if (!map.getCell(nx, ny).isWater) continue;

                const WaterPathfinder::Cell candidate{nx, ny};
                if (std::find(out.begin(), out.end(), candidate) == out.end()) {
                    out.push_back(candidate);
                }
            }
        }
    }
}

Game::NeutralLandInfo Game::analyzeNeutralLand(
    const Entity* owner, int startX, int startY) const
{
    NeutralLandInfo info;

    if (startX < 0 || startY < 0
        || startX >= static_cast<int>(map.getWidth())
        || startY >= static_cast<int>(map.getHeight())) {
        return info;
    }

    const TerritoryCell& start = map.getCell(startX, startY);
    if (start.isWater || start.owner != nullptr) {
        return info;
    }

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());
    const std::size_t cellCount = map.getWidth() * map.getHeight();

    std::vector<unsigned char> visited(cellCount, 0);
    std::vector<int> queue;
    queue.reserve(cellCount);

    const int startIndex = startY * width + startX;
    visited[startIndex] = 1;
    queue.push_back(startIndex);

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int current = queue[head];
        const int cx = current % width;
        const int cy = current / width;
        const TerritoryCell& cell = map.getCell(cx, cy);

        if (owner != nullptr && cell.owner == owner) {
            info.touchesOwner = true;
        }

        for (int i = 0; i < 4; ++i) {
            const int nx = cx + NEIGHBOR_X[i];
            const int ny = cy + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;

            const TerritoryCell& neighbor = map.getCell(nx, ny);

            if (neighbor.isWater) {
                if (cell.owner == nullptr) {
                    const WaterPathfinder::Cell water{nx, ny};
                    if (std::find(info.waterCells.begin(),
                                  info.waterCells.end(),
                                  water) == info.waterCells.end()) {
                        info.waterCells.push_back(water);
                    }
                }
                continue;
            }

            const int neighborIndex = ny * width + nx;
            if (visited[neighborIndex]) continue;

            visited[neighborIndex] = 1;
            queue.push_back(neighborIndex);
        }
    }

    info.valid = true;
    return info;
}

bool Game::entityWaterNeighbor(const Entity* entity, WaterPathfinder::Cell& out) const {
    if (entity == nullptr) return false;

    const int cols = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());

    for (int y = 0; y < rows; ++y)
    {
        for (int x = 0; x < cols; ++x)
        {
            const TerritoryCell& cell = map.getCell(x, y);
            if (cell.owner != entity) continue;

            for (int i = 0; i < 4; ++i)
            {
                const int nx = x + NEIGHBOR_X[i];
                const int ny = y + NEIGHBOR_Y[i];

                if (nx < 0 || ny < 0 || nx >= cols || ny >= rows) continue;

                if (map.getCell(nx, ny).isWater) {
                    out = {nx, ny};
                    return true;
                }
            }
        }
    }

    return false;
}

bool Game::entityTouchesWater(const Entity* entity) const {
    WaterPathfinder::Cell ignored{-1, -1};
    return entityWaterNeighbor(entity, ignored);
}

WaterPathfinder::Route Game::waterRoute(WaterPathfinder::Cell from,
                                        WaterPathfinder::Cell to,
                                        WaterPathfinder::Cell boat) {
    return water_pathfinder.findRoute(from, to, boat);
}

WaterPathfinder::Route Game::boatRoute(const Entity* from, const Entity* to) {
    std::vector<WaterPathfinder::Cell> fromWater;
    std::vector<WaterPathfinder::Cell> toWater;

    collectWaterNeighbors(from, fromWater);
    collectWaterNeighbors(to, toWater);

    return water_pathfinder.findRouteFromAny(fromWater, toWater);
}

bool Game::canTravelByWater(const Entity* from, const Entity* to) {
    return boatRoute(from, to).exists;
}

bool Game::canBoatToNeutral(Entity* owner, int x, int y) {
    if (owner == nullptr) {
        return false;
    }

    const NeutralLandInfo info = analyzeNeutralLand(owner, x, y);
    if (!info.valid || info.touchesOwner || info.waterCells.empty()) {
        return false;
    }

    std::vector<WaterPathfinder::Cell> fromWater;
    collectWaterNeighbors(owner, fromWater);

    return water_pathfinder.findRouteFromAny(fromWater, info.waterCells).exists;
}

bool Game::isNeutralLandReachableByLand(Entity* owner, int x, int y) const {
    if (owner == nullptr) return false;

    const NeutralLandInfo info = analyzeNeutralLand(owner, x, y);
    return info.valid && info.touchesOwner;
}

bool Game::spawnBoat(Entity* owner, Entity* destination, unsigned long troops) {
    if (owner == nullptr || destination == nullptr || troops < 1) return false;

    const WaterPathfinder::Route route = boatRoute(owner, destination);
    if (!route.exists || route.path.empty()) return false;

    // Las tropas se reservan definitivamente: el barco es su propio combustible
    // y, a diferencia de un ataque terrestre, no se devuelve al territorio.
    const std::size_t available = owner->getTroops();
    if (available < static_cast<std::size_t>(troops)) {
        troops = static_cast<unsigned long>(available);
    }
    if (troops < 1) return false;
    owner->setTroops(available - static_cast<std::size_t>(troops));

    // Igual que un ataque terrestre, lanzar un barco rompe la alianza.
    if (alliances.areAllied(owner, destination))
    {
        pushAllianceEvent(AllianceEvent::Type::Broken, destination);
        alliances.breakAlliance(owner, destination);
    }

    // El barco navega por los centros de las celdas del camino.
    std::vector<Vector2> path;
    path.reserve(route.path.size());
    for (const auto& cell : route.path) {
        path.push_back(Vector2{
            static_cast<float>(cell.first) + 0.5f,
            static_cast<float>(cell.second) + 0.5f
        });
    }

    boats.push_back(std::make_unique<Boat>(
        owner, std::move(path), Target::enemy(destination), troops));
    return true;
}

bool Game::spawnBoatToNeutral(Entity* owner, int x, int y,
                              unsigned long troops) {
    if (owner == nullptr || troops < 1) {
        return false;
    }

    const NeutralLandInfo info = analyzeNeutralLand(owner, x, y);
    if (!info.valid || info.touchesOwner || info.waterCells.empty()) {
        return false;
    }

    std::vector<WaterPathfinder::Cell> fromWater;
    collectWaterNeighbors(owner, fromWater);

    const WaterPathfinder::Route route =water_pathfinder.findRouteFromAny(fromWater, info.waterCells);
    if (!route.exists || route.path.empty()) {
        return false;
    }

    const std::size_t available = owner->getTroops();
    if (available < static_cast<std::size_t>(troops)) {
        troops = static_cast<unsigned long>(available);
    }
    if (troops < 1) {
        return false;
    }
    owner->setTroops(available - static_cast<std::size_t>(troops));

    std::vector<Vector2> path;
    path.reserve(route.path.size());
    for (const auto& cell : route.path) {
        path.push_back(Vector2{
            static_cast<float>(cell.first) + 0.5f,
            static_cast<float>(cell.second) + 0.5f
        });
    }

    boats.push_back(std::make_unique<Boat>(
        owner, std::move(path), Target::land(), troops));
    return true;
}

void Game::decayBoatTroops() {
    for (auto it = boats.begin(); it != boats.end(); ) {
        (*it)->decayTroops();
        if ((*it)->getTroops() < 1) {
            it = boats.erase(it);
        } else {
            ++it;
        }
    }
}

void Game::updateBoats(float deltaTime) {
    for (auto it = boats.begin(); it != boats.end(); ) {
        const Entity* owner = (*it)->getOwner();
        const Target& assaultTarget = (*it)->getAssaultTarget();

        const bool ownerAlive = std::any_of(
            entities.begin(), entities.end(),
            [owner](const Entity* entity) { return entity == owner; });

        bool targetAlive = true;

        if (assaultTarget.isEnemy()) {
            Entity* targetEntity = assaultTarget.getEntity();

            targetAlive = targetEntity != nullptr && std::any_of(
                entities.begin(), entities.end(),
                [targetEntity](const Entity* entity) {
                    return entity == targetEntity;
                });
        }

        if (!ownerAlive || !targetAlive) {
            it = boats.erase(it);
            continue;
        }

        (*it)->update(deltaTime);
        if ((*it)->hasArrived()) {
            // El barco se consume, pero sus tropas siguen como asalto naval.
            startNavalAssault(**it);
            it = boats.erase(it);
        } else {
            ++it;
        }
    }
}

// El asalto naval nace en la celda de agua de llegada. Solo se siembran como
// candidatas las celdas conquerables vecinas de ese punto, nunca la frontera
// terrestre del dueño.
void Game::startNavalAssault(const Boat& boat)
{
    Entity* owner = boat.getOwner();
    if (owner == nullptr) return;

    const Target target = boat.getAssaultTarget();
    if (target.isNone()) return;
    if (target.isEnemy() && target.getEntity() == nullptr) return;

    const int landingX = static_cast<int>(std::floor(boat.getTarget().x));
    const int landingY = static_cast<int>(std::floor(boat.getTarget().y));
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    if (landingX < 0 || landingY < 0
        || landingX >= columns || landingY >= rows) return;

    NavalAssault assault;
    assault.owner = owner;
    assault.target = target;
    assault.fuel = static_cast<std::size_t>(boat.getTroops());
    assault.resistance = std::max<std::size_t>(1, computeAttackResistance(target));
    assault.landing = {landingX, landingY};

    using Cell = std::pair<int, int>;
    for (int i = 0; i < 4; ++i)
    {
        const int nx = landingX + NEIGHBOR_X[i];
        const int ny = landingY + NEIGHBOR_Y[i];
        if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

        const Cell candidate{nx, ny};
        if (!isConquerable(map.getCell(nx, ny), target)) continue;
        if (std::find(assault.frontier.begin(), assault.frontier.end(), candidate)
            == assault.frontier.end())
        {
            assault.frontier.push_back(candidate);
        }
    }

    if (assault.frontier.empty()) return;

    naval_assaults.push_back(std::move(assault));
}

bool Game::expandNavalAssault(NavalAssault& assault)
{
    if (assault.owner == nullptr) return false;
    if (assault.fuel < assault.resistance) return false;

    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    const std::size_t resistance = std::max<std::size_t>(1, assault.resistance);

    using Cell = std::pair<int, int>;
    std::vector<Cell> captured;
    std::vector<Entity*> previousOwners;
    std::size_t spent = 0;

    for (const Cell& cell : assault.frontier)
    {
        if (spent + resistance > assault.fuel) break;

        const int x = cell.first;
        const int y = cell.second;
        if (x < 0 || y < 0 || x >= columns || y >= rows) continue;

        TerritoryCell& territory = map.getCell(x, y);
        if (!isConquerable(territory, assault.target)) continue;

        Entity* previous = territory.owner;
        previousOwners.push_back(previous);
        if (previous != nullptr) previous->removeCell();
        territory.owner = assault.owner;
        assault.owner->addCell();
        changed_cells.push_back(static_cast<std::size_t>(y) * columns + x);
        captured.push_back(cell);
        spent += resistance;
    }

    if (captured.empty()) return false;

    assault.fuel -= spent;

    // La frontera local se reconstruye solo desde las celdas tomadas por el
    // barco. Las celdas ya conquistadas dejan de ser candidatas.
    std::vector<Cell> nextFrontier;
    nextFrontier.reserve(captured.size() * 4);
    for (const Cell& cell : captured)
    {
        const int x = cell.first;
        const int y = cell.second;
        for (int i = 0; i < 4; ++i)
        {
            const int nx = x + NEIGHBOR_X[i];
            const int ny = y + NEIGHBOR_Y[i];
            if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;

            const Cell candidate{nx, ny};
            if (!isConquerable(map.getCell(nx, ny), assault.target)) continue;
            if (std::find(nextFrontier.begin(), nextFrontier.end(), candidate)
                == nextFrontier.end())
            {
                nextFrontier.push_back(candidate);
            }
        }
    }
    assault.frontier.swap(nextFrontier);

    //La frontera global del dueño se depura: las celdas que han dejado
    //de ser borde se eliminan por la llegada del barco.
    std::vector<Cell>& ownerFrontier = assault.owner->getFrontier();
    Entity* owner = assault.owner;

    ownerFrontier.erase(
        std::remove_if(ownerFrontier.begin(), ownerFrontier.end(),
            [this, owner](const Cell& cell) {
                return !isFrontierCell(cell.first, cell.second, owner);
            }),
        ownerFrontier.end());

    for (const Cell& cell : captured)
    {
        if (!isFrontierCell(cell.first, cell.second, owner)) continue;
        if (std::find(ownerFrontier.begin(), ownerFrontier.end(), cell)
            == ownerFrontier.end())
        {
            ownerFrontier.push_back(cell);
        }
    }

    for (std::size_t i = 0; i < captured.size(); ++i)
    {
        Entity* victim = previousOwners[i];
        if (victim == nullptr || victim == assault.owner) continue;
        addExposedFrontier(victim, captured[i].first, captured[i].second);
    }

    ++map_version;
    return true;
}

void Game::updateNavalAssaults(float deltaTime)
{
    if (naval_assaults.empty()) return;

    for (auto it = naval_assaults.begin(); it != naval_assaults.end(); )
    {
        NavalAssault& assault = *it;

        const bool ownerAlive = std::any_of(
            entities.begin(), entities.end(),
            [&assault](Entity* entity) { return entity == assault.owner; });

        bool targetAlive = true;

        if (assault.target.isEnemy()) {
            Entity* targetEntity = assault.target.getEntity();

            targetAlive = targetEntity != nullptr && std::any_of(
                entities.begin(), entities.end(),
                [targetEntity](Entity* entity) { return entity == targetEntity; });
        }

        if (!ownerAlive || !targetAlive
            || assault.frontier.empty()
            || assault.fuel < assault.resistance)
        {
            it = naval_assaults.erase(it);
            continue;
        }

        assault.timer += deltaTime;
        bool finished = false;
        while (assault.timer >= ATTACK_INTERVAL)
        {
            assault.timer -= ATTACK_INTERVAL;
            if (!expandNavalAssault(assault))
            {
                finished = true;
                break;
            }
            if (assault.frontier.empty() || assault.fuel < assault.resistance)
            {
                finished = true;
                break;
            }
        }

        if (finished) it = naval_assaults.erase(it);
        else ++it;
    }
}

#ifdef CONQUER_VERIFY_COUNTS
// Solo para pruebas: compara los contadores incrementales con un escaneo completo.
void Game::verifyCellCounts() const {
    static unsigned long checks = 0, errors = 0;
    for (Entity* entity : entities) {
        std::size_t scanned = 0;
        for (const TerritoryCell& cell : map.getCells()) if (cell.owner == entity) ++scanned;
        ++checks;
        if (scanned != entity->getCellCount()) {
            ++errors;
            Logger::error(("VERIFY: " + entity->getName() + " contador=" + std::to_string(entity->getCellCount())
                          + " real=" + std::to_string(scanned)).c_str());
        }
    }
    if (checks % 2000 < entities.size()) {
        Logger::info(("VERIFY: comprobaciones=" + std::to_string(checks) + " errores=" + std::to_string(errors)).c_str());
    }
}

#endif
