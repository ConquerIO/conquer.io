#include "ecs/systems/game/SpawnSystem.hpp"
#include "ecs/components/game/Nation.hpp"
#include "ecs/queries/NationQueries.hpp"
#include "ecs/queries/TerritoryQueries.hpp"
#include "ecs/systems/game/Ownership.hpp"
#include "ecs/resources/MatchState.hpp"
#include "ecs/resources/Random.hpp"
#include "services/Logger.hpp"
#include "world/Map.hpp"
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace spawn_system {

void update(entt::registry& registry, float deltaTime)
{
    MatchState& state = registry.ctx().get<MatchState>();
    if (state.phase != GamePhase::SPAWN) return;

    state.spawn_timer -= deltaTime;
    if (state.spawn_timer <= 0.0f) {
        placePlayer(registry);
        Logger::info("El tiempo de spawn ha terminado, comenzando partida...");
        state.phase = GamePhase::PLAYING;
    }
}

void spawnNation(entt::registry& registry, entt::entity entity, int x, int y)
{
    Map& map = registry.ctx().get<Map>();
    MapChanges& changes = registry.ctx().get<MapChanges>();

    for (int rowOffset = -1; rowOffset <= 1; ++rowOffset) {
        for (int columnOffset = -1; columnOffset <= 1; ++columnOffset) {
            const int nx = x + columnOffset;
            const int ny = y + rowOffset;

            // Comprobamos que no se salga de los límites del mapa
            if (nx < 0 || nx >= static_cast<int>(map.getWidth())
                || ny < 0 || ny >= static_cast<int>(map.getHeight())) {
                continue;
            }

            // Solo conquistamos si la celda es tierra y no tiene dueño
            TerritoryCell& cell = map.getCell(nx, ny);
            if (!cell.isWater && cell.owner == entt::null) {
                ownership::transferCell(registry, map, nx, ny, entity);
                ++changes.version;
            }
        }
    }

    // La base recién colocada define la frontera inicial de la nación.
    territory::rebuildFrontier(map, entity, registry.get<Frontier>(entity).cells);
}

/*
    Algoritmo basado en Poisson Disk Sampling: las bases se esparcen de forma
    natural por el mapa sin pegarse. Se usa la versión por rechazo: se prueban
    coordenadas al azar y se descartan las que caen dentro del radio de
    seguridad de otra base, reduciendo dicho radio si el mapa se llena.
*/
void placeBots(entt::registry& registry)
{
    constexpr float MIN_BASE_DISTANCE = 6.0f;
    constexpr int MAX_RADIUS_REDUCTIONS = 20;

    const Map& map = registry.ctx().get<Map>();
    Random& random = registry.ctx().get<Random>();
    const std::vector<entt::entity> nations = nation::ordered(registry);
    const entt::entity player = nation::player(registry);

    std::vector<std::pair<int, int>> bases;

    int landCells = 0;
    for (const auto& cell : map.getCells()) {
        if (!cell.isWater) landCells++;
    }

    float radius = std::sqrt(static_cast<float>(landCells) / nations.size()) * 0.75f;
    if (radius < MIN_BASE_DISTANCE) radius = MIN_BASE_DISTANCE;

    std::size_t placed = 0;
    for (entt::entity bot : nations) {
        if (bot == player) continue;

        bool botPlaced = false;
        int reductions = 0;

        while (!botPlaced) {
            for (int attempt = 0; attempt < 100; ++attempt) {
                const int randomX = random.intRange(0, static_cast<int>(map.getWidth()) - 1);
                const int randomY = random.intRange(0, static_cast<int>(map.getHeight()) - 1);

                // Tiene que caer en tierra firme
                if (map.getCell(randomX, randomY).isWater) continue;

                bool validPosition = true;
                for (const auto& base : bases) {
                    const float dx = static_cast<float>(randomX - base.first);
                    const float dy = static_cast<float>(randomY - base.second);
                    if (std::sqrt(dx * dx + dy * dy) < radius) {
                        validPosition = false;
                        break;
                    }
                }

                if (validPosition) {
                    spawnNation(registry, bot, randomX, randomY);
                    bases.push_back({randomX, randomY});
                    botPlaced = true;
                    ++placed;
                    break;
                }
            }

            if (!botPlaced) {
                radius *= 0.85f;
                reductions++;
                if (radius < MIN_BASE_DISTANCE || reductions >= MAX_RADIUS_REDUCTIONS) {
                    Logger::info(("Mapa saturado. Se colocaron " + std::to_string(placed) + " bots.").c_str());
                    return;
                }
            }
        }
    }
}

void placePlayer(entt::registry& registry)
{
    const Map& map = registry.ctx().get<Map>();
    int playerIndex = registry.ctx().get<MatchState>().spawn_preview;

    if (playerIndex == -1) {
        // Si el jugador no ha elegido un lugar a tiempo, se coloca en una celda libre aleatoria
        do {
            playerIndex = registry.ctx().get<Random>().intRange(0, static_cast<int>(map.getCells().size()) - 1);
        } while (map.getCellFromIndex(playerIndex).isWater
                 || map.getCellFromIndex(playerIndex).owner != entt::null);
    }

    const int playerX = playerIndex % map.getWidth();
    const int playerY = playerIndex / map.getWidth();

    spawnNation(registry, nation::player(registry), playerX, playerY);
}

void setPreview(entt::registry& registry, int targetIndex)
{
    MatchState& state = registry.ctx().get<MatchState>();
    const Map& map = registry.ctx().get<Map>();

    // Si ya no estamos en fase de cortesía, ignoramos el clic
    if (state.phase != GamePhase::SPAWN) return;

    // Si el clic fue fuera de los límites del mapa, lo ignoramos
    if (targetIndex < 0 || static_cast<std::size_t>(targetIndex) >= map.getCells().size()) return;

    // Solo permitimos elegir si es tierra firme y no pertenece a nadie aún
    const TerritoryCell& cell = map.getCellFromIndex(targetIndex);
    if (!cell.isWater && cell.owner == entt::null) {
        state.spawn_preview = targetIndex;
    }
}

} // namespace spawn_system
