#include "match/Match.hpp"
#include "ecs/components/game/BotBrain.hpp"
#include "ecs/factories/NationFactory.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/WaterQueries.hpp"
#include "ecs/resources/Fleet.hpp"
#include "ecs/systems/game/AllianceSystem.hpp"
#include "ecs/systems/game/BoatSystem.hpp"
#include "ecs/systems/game/BotAISystem.hpp"
#include "ecs/systems/game/CombatActions.hpp"
#include "ecs/systems/game/DeathSystem.hpp"
#include "ecs/systems/game/NavalAssaultSystem.hpp"
#include "ecs/systems/game/PlayerAttackSystem.hpp"
#include "ecs/systems/game/SpawnSystem.hpp"
#include "ecs/systems/game/TroopGrowthSystem.hpp"
#include "ecs/systems/game/VictorySystem.hpp"
#include "services/Logger.hpp"
#include "world/WaterPathfinder.hpp"

Match::Match(std::string playerName, Color playerColor, const GameConfig& config)
    : config(config),
      player_name(std::move(playerName)),
      player_color(playerColor)
{
    auto& ctx = reg.ctx();
    ctx.emplace<GameConfig>(config);
    ctx.emplace<BotTuning>(tuningFor(config.difficulty));
    ctx.emplace<MatchState>();
    ctx.emplace<MapChanges>();
    ctx.emplace<AllianceEventQueue>();
    ctx.emplace<Fleet>();
    ctx.emplace<AllianceManager>();
    ctx.emplace<WaterPathfinder>();
    ctx.emplace<Map>(loadMap());

    Logger::info("Creando entidades...");
    nation_factory::createAll(reg, player_name, player_color, config, ctx.get<BotTuning>());
}

Map Match::loadMap() const
{
    if (config.map_type == MapType::MAP_FILE && !config.map_filename.empty()) {
        return Map::fromImage(config.map_filename.c_str());
    }
    return Map::generateMap(500, 500);
}

void Match::reset()
{
    auto& ctx = reg.ctx();

    ctx.get<MatchState>() = MatchState{};
    ctx.get<AllianceEventQueue>().events.clear();
    ctx.get<Fleet>() = Fleet{};

    MapChanges& changes = ctx.get<MapChanges>();
    changes.cells.clear();
    ++changes.generation;
    ++changes.version;

    ctx.get<Map>() = loadMap();
    ctx.get<WaterPathfinder>().invalidate();

    reg.clear();
    const BotTuning& tuning = ctx.get<BotTuning>();
    nation_factory::createAll(reg, player_name, player_color, config, tuning);
    ctx.get<AllianceManager>().reset(reg, config.numero_bots + 1);

    for (auto [bot, brain] : reg.view<BotBrain>().each()) {
        bot_ai_system::resetBrain(brain, tuning);
    }

    // Esparce a los bots por el mapa
    spawn_system::placeBots(reg);
}

void Match::update(float deltaTime)
{
    MatchState& state = reg.ctx().get<MatchState>();

    if (state.phase == GamePhase::SPAWN) {
        spawn_system::update(reg, deltaTime);
        return;
    }

    if (state.game_over) return;

    state.time += deltaTime;

    // El orden de los sistemas es el mismo que el del antiguo Game::update.
    alliance_system::update(reg);
#ifdef CONQUER_VERIFY_COUNTS
    verifyCellCounts();
#endif
    death_system::update(reg);
    boat_system::update(reg, deltaTime);
    naval_assault_system::update(reg, deltaTime);
    victory_system::update(reg);
    troop_growth_system::update(reg, deltaTime);
    player_attack_system::update(reg, deltaTime);
    bot_ai_system::update(reg, deltaTime);
}

// ---- Acciones del jugador ---------------------------------------------------

void Match::setPlayerTarget(const Target& target, float ratio)
{
    const entt::entity player = getPlayer();
    // Se rompe la alianza al atacar
    combat::breakAllianceOnAttack(reg, player, target.getEntity());
    combat::beginAttack(reg, player, target, ratio);
}

void Match::cancelPlayerAttack()
{
    combat::endAttack(reg, getPlayer());
}

void Match::setSpawnPreview(int targetIndex)
{
    spawn_system::setPreview(reg, targetIndex);
}

bool Match::spawnBoat(entt::entity owner, entt::entity destination, unsigned long troops)
{
    return boat_system::spawnBoat(reg, owner, destination, troops);
}

bool Match::spawnBoatToNeutral(entt::entity owner, int x, int y, unsigned long troops)
{
    return boat_system::spawnBoatToNeutral(reg, owner, x, y, troops);
}

void Match::takeAllianceEvents(std::vector<AllianceEvent>& out)
{
    std::vector<AllianceEvent>& events = reg.ctx().get<AllianceEventQueue>().events;
    out.swap(events);
    events.clear();
}

void Match::takeChangedCells(std::vector<std::size_t>& out)
{
    std::vector<std::size_t>& cells = reg.ctx().get<MapChanges>().cells;
    out.swap(cells);
    cells.clear();
}

// ---- Estado de la partida ---------------------------------------------------

entt::entity Match::getPlayer() const { return reg.ctx().get<MatchState>().player; }
const Map& Match::getMap() const { return reg.ctx().get<Map>(); }
float Match::getTime() const { return reg.ctx().get<MatchState>().time; }
bool Match::isOver() const { return reg.ctx().get<MatchState>().game_over; }
entt::entity Match::getWinner() const { return reg.ctx().get<MatchState>().winner; }
GamePhase Match::getPhase() const { return reg.ctx().get<MatchState>().phase; }
float Match::getSpawnTimer() const { return reg.ctx().get<MatchState>().spawn_timer; }
int Match::getSpawnPreview() const { return reg.ctx().get<MatchState>().spawn_preview; }
float Match::getTickTimer() const { return reg.ctx().get<MatchState>().tick_timer; }
unsigned Match::getMapGeneration() const { return reg.ctx().get<MapChanges>().generation; }
unsigned Match::getMapVersion() const { return reg.ctx().get<MapChanges>().version; }
std::size_t Match::getLandCellCount() const { return nation::landCellCount(getMap()); }
const std::vector<Boat>& Match::getBoats() const { return reg.ctx().get<Fleet>().boats; }
std::vector<entt::entity> Match::getNations() const { return nation::ordered(reg); }
AllianceManager& Match::getAlliances() { return reg.ctx().get<AllianceManager>(); }
const AllianceManager& Match::getAlliances() const { return reg.ctx().get<AllianceManager>(); }

// ---- Consultas sobre naciones -----------------------------------------------

const NationInfo& Match::info(entt::entity nation) const { return reg.get<NationInfo>(nation); }
std::size_t Match::troops(entt::entity nation) const { return nation::troops(reg, nation); }
void Match::setTroops(entt::entity nation, std::size_t value) { reg.get<Troops>(nation).value = value; }
std::size_t Match::cellCount(entt::entity nation) const { return nation::cellCount(reg, nation); }
const std::vector<std::pair<int, int>>& Match::frontier(entt::entity nation) const { return reg.get<Frontier>(nation).cells; }
const Attack& Match::attack(entt::entity nation) const { return reg.get<Attack>(nation); }
float Match::getInterest(entt::entity nation) const { return nation::interest(reg, nation); }
float Match::getTroopLimit(entt::entity nation) const { return nation::troopLimit(reg, nation); }

bool Match::canTravelByWater(entt::entity from, entt::entity to)
{
    return water::canTravelByWater(reg, from, to);
}

bool Match::canBoatToNeutral(entt::entity owner, int x, int y)
{
    return water::canBoatToNeutral(reg, owner, x, y);
}

bool Match::isNeutralLandReachableByLand(entt::entity owner, int x, int y) const
{
    return water::isNeutralLandReachableByLand(reg, owner, x, y);
}

#ifdef CONQUER_VERIFY_COUNTS
// Solo para pruebas: compara los contadores incrementales con un escaneo completo.
void Match::verifyCellCounts() const {
    static unsigned long checks = 0, errors = 0;
    const std::vector<entt::entity> nations = getNations();
    for (entt::entity entity : nations) {
        std::size_t scanned = 0;
        for (const TerritoryCell& cell : getMap().getCells()) if (cell.owner == entity) ++scanned;
        ++checks;
        const std::size_t counted = cellCount(entity);
        if (scanned != counted) {
            ++errors;
            Logger::error(("VERIFY: " + info(entity).name + " contador=" + std::to_string(counted)
                          + " real=" + std::to_string(scanned)).c_str());
        }
    }
    if (checks % 2000 < nations.size()) {
        Logger::info(("VERIFY: comprobaciones=" + std::to_string(checks) + " errores=" + std::to_string(errors)).c_str());
    }
}
#endif
