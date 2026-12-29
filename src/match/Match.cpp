#include "match/Match.hpp"
#include "ecs/components/game/BotBrain.hpp"
#include "ecs/factories/NationFactory.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include <unordered_map>
#include <limits>
#include <algorithm>
#include "ecs/queries/WaterQueries.hpp"
#include "ecs/resources/Random.hpp"
#include "services/AppSettings.hpp"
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
#include "world/MapTopology.hpp"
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
    seedRandom();
    ctx.emplace<MapChanges>();
    ctx.emplace<entt::dispatcher>();
    ctx.emplace<AllianceManager>();
    ctx.emplace<WaterPathfinder>();
    ctx.emplace<Map>(loadMap());
    ctx.emplace<MapTopology>().build(ctx.get<Map>());

    Logger::info("Creando entidades...");
    nation_factory::createAll(reg, player_name, player_color, config, ctx.get<BotTuning>());
}

void Match::seedRandom()
{
    const std::uint32_t seed = AppSettings::fixedSeed.value_or(std::random_device{}());
    reg.ctx().insert_or_assign(Random{seed});
    reg.ctx().get<MatchState>().seed = seed;
    Logger::info(("Semilla de la partida: " + std::to_string(seed)).c_str());
}

Map Match::loadMap()
{
    if (config.map_type == MapType::MAP_FILE && !config.map_filename.empty()) {
        return Map::fromImage(config.map_filename.c_str());
    }
    return Map::generateMap(500, 500, reg.ctx().get<Random>());
}

void Match::reset()
{
    auto& ctx = reg.ctx();

    ctx.get<MatchState>() = MatchState{};
    seedRandom();
    ctx.get<entt::dispatcher>().clear(); // descarta eventos pendientes, conserva suscriptores

    MapChanges& changes = ctx.get<MapChanges>();
    changes.cells.clear();
    ++changes.generation;
    ++changes.version;

    ctx.get<Map>() = loadMap();
    ctx.get<MapTopology>().build(ctx.get<Map>());
    ctx.get<WaterPathfinder>().invalidate();

    reg.clear();
    const BotTuning& tuning = ctx.get<BotTuning>();
    nation_factory::createAll(reg, player_name, player_color, config, tuning);
    ctx.get<AllianceManager>().reset(reg, config.numero_bots + 1);

    for (auto [bot, brain] : reg.view<BotBrain>().each()) {
        bot_ai_system::resetBrain(brain, tuning, ctx.get<Random>());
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

    // Entrega los eventos del frame a los suscriptores.
    events().update();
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

entt::dispatcher& Match::events()
{
    return reg.ctx().get<entt::dispatcher>();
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
float Match::maxAttackRatio() const{
    return combat::maxAttackRatio(reg);
}
bool Match::isOver() const { return reg.ctx().get<MatchState>().game_over; }
entt::entity Match::getWinner() const { return reg.ctx().get<MatchState>().winner; }
GamePhase Match::getPhase() const { return reg.ctx().get<MatchState>().phase; }
float Match::getSpawnTimer() const { return reg.ctx().get<MatchState>().spawn_timer; }
int Match::getSpawnPreview() const { return reg.ctx().get<MatchState>().spawn_preview; }
float Match::getTickTimer() const { return reg.ctx().get<MatchState>().tick_timer; }
unsigned Match::getMapGeneration() const { return reg.ctx().get<MapChanges>().generation; }
unsigned Match::getMapVersion() const { return reg.ctx().get<MapChanges>().version; }
std::size_t Match::getLandCellCount() const { return nation::landCellCount(getMap()); }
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

bool Match::isAlliedBot(entt::entity entity) const{
    if (entity == entt::null || !reg.valid(entity) || !reg.all_of<BotBrain>(entity)){
        return false;
    }
    return reg.ctx().get<AllianceManager>().areAllied(getPlayer(), entity);
}

bool Match::canRecommendAttack(entt::entity bot, entt::entity target) const{
    if (!isAlliedBot(bot)){
        return false;
    }
    if (!nation::alive(reg, target) || nation::cellCount(reg, target) == 0){
        return false;
    }
    if (target == bot || target == getPlayer()){
        return false;
    }

    const AllianceManager& alliances = reg.ctx().get<AllianceManager>();
    if (alliances.areAllied(bot, target)){
        return false;
    }

    return territory::hasLandBorder(reg, bot, target) || water::canTravelByWater(reg, bot, target);
}

bool Match::recommendAttack(entt::entity bot, entt::entity target){
    if (!canRecommendAttack(bot, target)){
        return false;
    }
    BotBrain& brain = reg.get<BotBrain>(bot);
    brain.recommended_target = target;
    brain.recommended_target_name = reg.get<NationInfo>(target).name;
    return true;
}

#ifdef CONQUER_VERIFY_COUNTS
// Solo para pruebas: compara los contadores incrementales (celdas y costa de
// cada nación) con un recorrido completo del mapa.
void Match::verifyCellCounts() const {
    static unsigned long checks = 0, errors = 0;
    const Map& map = getMap();
    const int columns = static_cast<int>(map.getWidth());
    const int rows = static_cast<int>(map.getHeight());
    const std::vector<entt::entity> nations = getNations();

    const MapTopology& topology = reg.ctx().get<MapTopology>();

    // Celdas neutrales por región
    std::vector<int> neutral(topology.regions.size(), 0);
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const TerritoryCell& cell = map.getCell(x, y);
            if (!cell.isWater && cell.owner == entt::null) ++neutral[static_cast<std::size_t>(topology.regionAt(x, y))];
        }
    }
    for (std::size_t region = 0; region < neutral.size(); ++region) {
        if (neutral[region] != topology.regions[region].neutralCells) {
            ++errors;
            Logger::error(("VERIFY: región " + std::to_string(region) + " neutrales=" + std::to_string(topology.regions[region].neutralCells)
                          + " real=" + std::to_string(neutral[region])).c_str());
        }
    }

    for (entt::entity entity : nations) {
        std::size_t scanned = 0;
        std::unordered_map<int, int> coast;
        std::unordered_map<int, int> presence;
        std::int64_t columnSum = 0, rowSum = 0;
        int minColumn = std::numeric_limits<int>::max(), maxColumn = std::numeric_limits<int>::min();
        int minRow = std::numeric_limits<int>::max(), maxRow = std::numeric_limits<int>::min();
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < columns; ++x) {
                if (map.getCell(x, y).owner != entity) continue;
                ++scanned;
                ++presence[topology.regionAt(x, y)];
                columnSum += x; rowSum += y;
                minColumn = std::min(minColumn, x); maxColumn = std::max(maxColumn, x);
                minRow = std::min(minRow, y); maxRow = std::max(maxRow, y);
                for (int i = 0; i < 4; ++i) {
                    const int nx = x + territory::NEIGHBOR_X[i];
                    const int ny = y + territory::NEIGHBOR_Y[i];
                    if (nx < 0 || ny < 0 || nx >= columns || ny >= rows) continue;
                    if (map.getCell(nx, ny).isWater) ++coast[ny * columns + nx];
                }
            }
        }
        ++checks;

        const std::size_t counted = cellCount(entity);
        if (scanned != counted) {
            ++errors;
            Logger::error(("VERIFY: " + info(entity).name + " contador=" + std::to_string(counted)
                          + " real=" + std::to_string(scanned)).c_str());
        }

        const auto& cached = reg.get<Coast>(entity).water;
        bool coastOk = cached.size() == coast.size();
        for (const auto& [index, count] : coast) {
            const auto it = cached.find(index);
            if (it == cached.end() || it->second != count) { coastOk = false; break; }
        }
        const TerritoryShape& shape = reg.get<TerritoryShape>(entity);
        if (static_cast<std::size_t>(shape.cells) != scanned || shape.columnSum != columnSum || shape.rowSum != rowSum
            || shape.minColumn != minColumn || shape.maxColumn != maxColumn || shape.minRow != minRow || shape.maxRow != maxRow) {
            ++errors;
            Logger::error(("VERIFY: forma del territorio de " + info(entity).name + " no cuadra").c_str());
        }
        if (presence != reg.get<RegionPresence>(entity).cells) {
            ++errors;
            Logger::error(("VERIFY: presencia por región de " + info(entity).name + " no cuadra").c_str());
        }
        if (!coastOk) {
            ++errors;
            Logger::error(("VERIFY: costa de " + info(entity).name + " cacheada=" + std::to_string(cached.size())
                          + " real=" + std::to_string(coast.size())).c_str());
        }
    }
    if (checks % 2000 < nations.size()) {
        Logger::info(("VERIFY: comprobaciones=" + std::to_string(checks) + " errores=" + std::to_string(errors)).c_str());
    }
}
#endif
