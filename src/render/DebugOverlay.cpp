#include "render/DebugOverlay.hpp"

#include "match/Match.hpp"
#include "ecs/resources/Events.hpp"
#include "config/GameConfig.hpp"
#include "services/Localization.hpp"
#include "services/LocalizationKeys.hpp"
#include "world/TerritoryCell.hpp"

#include <raylib.h>
#include <rlgl.h>
#include "imgui.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
constexpr float PANEL_MARGIN = 12.0f;
//esta constante es lo de la opacidad
constexpr float PANEL_ALPHA = 0.55f;    
constexpr float GAME_PANEL_WIDTH = 410.0f;
constexpr float TECH_PANEL_WIDTH = 390.0f;
constexpr float LABEL_WIDTH = 145.0f;
constexpr int MAX_BOTS_SHOWN = 4;

//buffer estatico
template <typename... Args>
std::string format(const char* fmt, Args... args)
{
    char buffer[256];
    std::snprintf(buffer, sizeof(buffer), fmt, args...);
    return std::string(buffer);
}

ImVec4 toImVec4(Color color)
{
    return ImVec4(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1.0f);
}

std::string colorHex(Color color)
{
    return format("#%02X%02X%02X", color.r, color.g, color.b);
}

//para establecer el formaro que se imprime los bytes
std::string formatBytes(std::size_t bytes)
{
    constexpr double KB = 1024.0;
    constexpr double MB = KB * 1024.0;
    constexpr double GB = MB * 1024.0;

    if (bytes < static_cast<std::size_t>(KB)){
        return format("%zu B", bytes);
    }

    if (bytes < static_cast<std::size_t>(MB)){
        return format("%.1f KB", static_cast<double>(bytes) / KB);

    }
    if (bytes < static_cast<std::size_t>(GB)){
        return format("%.1f MB", static_cast<double>(bytes) / MB);
    }
    return format("%.2f GB", static_cast<double>(bytes) / GB);
}

//para el formato del reloj 
std::string formatClock(double seconds)
{
    const int total = static_cast<int>(seconds);
    return format("%02d:%02d", total / 60, total % 60);
}

//para el formato de la dificultad
std::string difficultyName(BotDifficulty difficulty)
{
    switch (difficulty)
    {
        case BotDifficulty::VERY_EASY: return Loc::tr(LocKey::Customize::DifficultyVeryEasy);
        case BotDifficulty::EASY:      return Loc::tr(LocKey::Customize::DifficultyEasy);
        case BotDifficulty::MEDIUM:    return Loc::tr(LocKey::Customize::DifficultyMedium);
        case BotDifficulty::HARD:      return Loc::tr(LocKey::Customize::DifficultyHard);
        case BotDifficulty::EXTREME:   return Loc::tr(LocKey::Customize::DifficultyExtreme);
    }
    return "?";
}

//para la etiqueta del nombre de donde atacas
std::string targetName(const Match& game, const Target& target)
{
    if (target.isNone()) {
        return Loc::tr(LocKey::Debug::None);
    }
    if (target.isLand()) {
        return Loc::tr(LocKey::Debug::Land);
    }

    entt::entity entity = target.getEntity();
    return entity != entt::null
        ? Loc::fmt(LocKey::Debug::EnemyNamed, {{"name", game.info(entity).name}})
        : Loc::tr(LocKey::Debug::Enemy);
}

//version GL
std::string openGlName()
{
    switch (rlGetVersion())
    {
        case RL_OPENGL_11: return "1.1";
        case RL_OPENGL_21: return "2.1";
        case RL_OPENGL_33: return "3.3";
        case RL_OPENGL_43: return "4.3";
        case RL_OPENGL_ES_20: return "ES 2.0";
        case RL_OPENGL_ES_30: return "ES 3.0";
        default: return "?";
    }
}

//para formato de la arquitectura
std::string architectureName()
{
#if defined(__x86_64__) || defined(_M_X64)
    return "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#else
    return Loc::tr(LocKey::Debug::ArchOther);
#endif
}

//para sacar la version del compilador
std::string compilerName()
{
#if defined(_MSC_VER)
    return "MSVC " + std::to_string(_MSC_FULL_VER);
#elif defined(__VERSION__)
    std::string version = __VERSION__;
    const std::size_t space = version.find(' ');
    if (space != std::string::npos) version.resize(space);
    return version;
#else
    return Loc::tr(LocKey::Debug::Unknown);
#endif
}

//se hace el panel iniciar a mostrar
void beginPanel(const char* id, ImVec2 position, float width)
{
    ImGui::SetNextWindowPos(position, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(PANEL_ALPHA);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 4.0f));

    ImGui::Begin(id, nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
        | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs
        | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
}

void endPanel()
{
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void section(const char* key)
{
    const std::string title = Loc::tr(key);
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.48f, 0.80f, 1.0f, 1.0f), "%s", title.c_str());
    ImGui::Separator();
}


void kv(const char* label, const char* value)
{
    ImGui::TextDisabled("%s", label);
    const float labelWidth = ImGui::CalcTextSize(label).x;
    ImGui::SameLine(std::max(LABEL_WIDTH, labelWidth + 12.0f));

    ImGui::TextUnformatted(value);
}

void kv(const char* label, const std::string& value)
{
    kv(label, value.c_str());
}

void kvKey(const char* labelKey, const std::string& value)
{
    const std::string label = Loc::tr(labelKey);
    kv(label.c_str(), value);
}

void kvKey(const char* labelKey, const char* valueKey)
{
    const std::string label = Loc::tr(labelKey);
    const std::string value = Loc::tr(valueKey);
    kv(label.c_str(), value.c_str());
}

void kvColor(const char* labelKey, const char* id, Color color)
{
    const std::string label = Loc::tr(labelKey);
    ImGui::TextDisabled("%s", label.c_str());
    ImGui::SameLine(LABEL_WIDTH);
    ImGui::ColorButton(id, toImVec4(color),ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,ImVec2(14.0f, 14.0f));
    ImGui::SameLine();
    ImGui::TextUnformatted(colorHex(color).c_str());
}
}

//dibuja la pantalla con los dos paneles
void DebugOverlay::draw(const Match& game, const GameConfig& config, float deltaTime)
{
    fps_history[fps_head] = static_cast<float>(GetFPS());
    fps_head = (fps_head + 1) % FPS_HISTORY;
    if (fps_count < FPS_HISTORY) ++fps_count;

    if (!visible) return;

    system.update(deltaTime);

    drawGamePanel(game, config);
    drawTechPanel(game);
}

//dibuja el panel de la partida
void DebugOverlay::drawGamePanel(const Match& game, const GameConfig& config)
{
    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();
    const std::vector<entt::entity> entities = game.getNations();
    const MapType map_type = config.map_type;
    const std::string map_file = config.map_filename;

    std::size_t land_cells = 0;
    std::size_t water_cells = 0;
    std::size_t neutral_cells = 0;
    std::unordered_map<entt::entity, std::size_t> owned_cells;
    owned_cells.reserve(entities.size());


    //saca las celdas que son agua, tierra y de un usuario
    for (const TerritoryCell& cell : map.getCells())
    {
        if (cell.isWater)
        {
            ++water_cells;
            continue;
        }

        ++land_cells;

        if (cell.owner == entt::null)
        {
            ++neutral_cells;
            continue;
        }

        ++owned_cells[cell.owner];
    }

    const auto player_cells_it = owned_cells.find(player);
    const std::size_t player_cells = player_cells_it != owned_cells.end() ? player_cells_it->second : 0;

    //porcentaje de celdas respecto al total
    const double player_percent = land_cells == 0 ? 0.0 : 100.0 * static_cast<double>(player_cells) / static_cast<double>(land_cells);

    const std::size_t initial_bots = config.numero_bots;
    const std::size_t alive_bots = entities.empty() ? 0 : entities.size() - 1;
    const std::size_t eliminated_bots = eliminated;

    const float next_tick = std::max(0.0f, Match::TICK_INTERVAL - game.getTickTimer());

    beginPanel("##debug_game", ImVec2(PANEL_MARGIN, PANEL_MARGIN),GAME_PANEL_WIDTH);

    section(LocKey::Debug::SectionGame);
    kvKey(LocKey::Debug::Entities,
          Loc::fmt(LocKey::Debug::EntitiesValue,
                   {{"total", std::to_string(entities.size())}, {"bots", std::to_string(alive_bots)}}));
    kvKey(LocKey::Debug::Map, format("%zu x %zu", map.getWidth(), map.getHeight()));
    {
        const std::string mapType = (map_type == MapType::MAP_FILE && !map_file.empty())
            ? Loc::fmt(LocKey::Debug::TypeFile, {{"file", map_file}})
            : Loc::tr(LocKey::Debug::TypeProcedural);
        kvKey(LocKey::Debug::Type, mapType);
    }
    kvKey(LocKey::Debug::Cells,
          Loc::fmt(LocKey::Debug::CellsValue,
                   {{"total", std::to_string(map.getCells().size())},
                    {"land", std::to_string(land_cells)},
                    {"water", std::to_string(water_cells)}}));
    kvKey(LocKey::Debug::Neutrals,
          Loc::fmt(LocKey::Debug::NeutralsValue, {{"count", std::to_string(neutral_cells)}}));
    kvKey(LocKey::Debug::InitialTroops,
          Loc::fmt(LocKey::Debug::InitialTroopsValue,
                   {{"player", std::to_string(config.initial_troops)}, {"bots", std::to_string(config.bot_troops)}}));
    kvKey(LocKey::Debug::Interest,
          Loc::fmt(LocKey::Debug::InterestValue,
                   {{"rate", format("%.1f", game.getInterest(player) * 100.0f)},
                    {"limit", format("%.0f", game.getTroopLimit(player))}}));
    kvKey(LocKey::Debug::Territory,
          Loc::fmt(LocKey::Debug::TerritoryValue,
                   {{"percent", format("%.2f", player_percent)},
                    {"cells", std::to_string(player_cells)},
                    {"land", std::to_string(land_cells)}}));
    kvKey(LocKey::Debug::BotDifficulty, difficultyName(config.difficulty));

    section(LocKey::Debug::SectionPlayer);
    kvKey(LocKey::Debug::Name, game.info(player).name);
    kvColor(LocKey::Debug::Color, "##player_color", game.info(player).color);
    kvKey(LocKey::Debug::Troops,
          Loc::fmt(LocKey::Debug::TroopsValue,
                   {{"troops", std::to_string(game.troops(player))}, {"fuel", std::to_string(game.attack(player).fuel)}}));
    kvKey(LocKey::Debug::Target, targetName(game, game.attack(player).target));
    kvKey(LocKey::Debug::CellsFrontier,
          format("%zu / %zu", player_cells, game.frontier(player).size()));

    section(LocKey::Debug::SectionAlliances);
    {
        const AllianceManager& alliances = game.getAlliances();

        kvKey(LocKey::Debug::Allies, std::to_string(alliances.countAllies(player)));
        kvKey(LocKey::Debug::RequestsReceived, std::to_string(alliances.countPendingTo(player)));
        kvKey(LocKey::Debug::RequestsSent, std::to_string(alliances.countPendingFrom(player)));

        float cooldown = 0.0f;
        const Target& target = game.attack(player).target;

        if (target.isEnemy() && target.getEntity() != entt::null){
            cooldown = alliances.cooldownRemaining(player, target.getEntity(), game.getTime());
        }

        const std::string cooldownValue = cooldown > 0.0f
            ? format("%.1f s", cooldown)
            : Loc::tr(LocKey::Debug::None);
        kvKey(LocKey::Debug::TargetCooldown, cooldownValue);
    }

    section(LocKey::Debug::SectionBots);
    if (alive_bots == 0)
    {
        kvKey(LocKey::Debug::State, LocKey::Debug::NoBotsAlive);
    }
    else
    {
        const std::size_t shown = std::min<std::size_t>(alive_bots, MAX_BOTS_SHOWN);
        for (std::size_t i = 0; i < shown; ++i)
        {
            entt::entity bot = entities[i + 1];
            const std::string label = Loc::fmt(LocKey::Debug::BotLabel, {{"index", std::to_string(i + 1)}});
            const std::string id = format("##bot_color_%zu", i);

            ImGui::TextDisabled("%s", label.c_str());
            ImGui::SameLine(LABEL_WIDTH);
            ImGui::ColorButton(id.c_str(), toImVec4(game.info(bot).color),
                               ImGuiColorEditFlags_NoTooltip
                               | ImGuiColorEditFlags_NoDragDrop,
                               ImVec2(14.0f, 14.0f));
            ImGui::SameLine();
            const auto bot_cells = owned_cells.find(bot);
            // t es tropas, c es celdas
            const std::string botValue = Loc::fmt(LocKey::Debug::BotValue,
                {{"troops", std::to_string(game.troops(bot))},
                 {"cells", std::to_string(bot_cells != owned_cells.end() ? bot_cells->second : 0)}});
            ImGui::TextUnformatted(botValue.c_str());
        }

        //si no caben se indica que hay mas 
        if (alive_bots > shown)
        {
            const std::string more = Loc::fmt(LocKey::Debug::MoreBots, {{"count", std::to_string(alive_bots - shown)}});
            ImGui::TextDisabled("%s", more.c_str());
        }
    }
    kvKey(LocKey::Debug::Eliminated, format("%zu / %zu", eliminated_bots, initial_bots));

    section(LocKey::Debug::SectionState);
    kvKey(LocKey::Debug::Time, formatClock(game.getTime()));
    kvKey(LocKey::Debug::Seed, format("%u", game.registry().ctx().get<MatchState>().seed));
    kvKey(LocKey::Debug::Phase, Loc::tr(game.getPhase() == GamePhase::SPAWN
                                        ? LocKey::Debug::PhaseSpawn
                                        : LocKey::Debug::PhasePlaying));
    if (game.getPhase() == GamePhase::SPAWN)
    {
        kvKey(LocKey::Debug::SpawnIn, format("%.1f s", game.getSpawnTimer()));
    }
    else
    {
        kvKey(LocKey::Debug::NextTick, format("%.2f s", next_tick));
    }
    if (game.isOver())
    {
        kvKey(LocKey::Debug::Result, LocKey::Hud::GameOver);
    }
    else if (game.getWinner() != entt::null)
    {
        kvKey(LocKey::Debug::Winner, game.info(game.getWinner()).name);
    }

    endPanel();
}

//dibuja el panel de rendimiento
void DebugOverlay::drawTechPanel(const Match& game)
{
    const Map& map = game.getMap();
    const std::vector<entt::entity> entities = game.getNations();

    const ImGuiIO& io = ImGui::GetIO();
    const float x = std::max(PANEL_MARGIN,
                             io.DisplaySize.x - TECH_PANEL_WIDTH - PANEL_MARGIN);

    beginPanel("##debug_tech", ImVec2(x, PANEL_MARGIN), TECH_PANEL_WIDTH);

    section(LocKey::Debug::SectionPerformance);
    kv("FPS", format("%d", GetFPS()));
    kv("Frame", format("%.2f ms", GetFrameTime() * 1000.0f));

    if (fps_count > 1)
    {
        const int offset =
            (fps_head - fps_count + FPS_HISTORY) % FPS_HISTORY;
        ImGui::PlotLines("##fps_graph", fps_history, fps_count, offset,
                         nullptr, 0.0f, FLT_MAX, ImVec2(-FLT_MIN, 42.0f));
    }

    kvKey(LocKey::Debug::Window, format("%d x %d", GetScreenWidth(), GetScreenHeight()));
    kvKey(LocKey::Debug::Render, format("%d x %d", GetRenderWidth(), GetRenderHeight()));
    kvKey(LocKey::Debug::DpiHz, format("%.2f / %d Hz",
                                       GetWindowScaleDPI().x,
                                       GetMonitorRefreshRate(GetCurrentMonitor())));
    kv("OpenGL", openGlName());

    section(LocKey::Debug::SectionSystem);
    if (system.available())
    {
        kvKey(LocKey::Debug::CpuProcess, format("%.1f %%", system.processCpuPercent()));
        kvKey(LocKey::Debug::CpuSystem, format("%.1f %%", system.systemCpuPercent()));
        kvKey(LocKey::Debug::Cores, format("%d", SystemStats::cpuCoreCount()));
        kvKey(LocKey::Debug::RamProcess,
              Loc::fmt(LocKey::Debug::RamProcessValue,
                       {{"used", formatBytes(system.processRssBytes())},
                        {"peak", formatBytes(system.processPeakRssBytes())}}));
        kvKey(LocKey::Debug::RamSystem,
              Loc::fmt(LocKey::Debug::RamSystemValue,
                       {{"available", formatBytes(system.systemAvailableBytes())},
                        {"total", formatBytes(system.systemTotalBytes())}}));
        kvKey(LocKey::Debug::Threads, format("%d", system.threadCount()));
        kvKey(LocKey::Debug::PageFaults, format("%lu / %lu",
                                                system.minorFaults(), system.majorFaults()));
    }
    else
    {
        kvKey(LocKey::Debug::Metrics, LocKey::Debug::MetricsUnavailable);
    }

    section(LocKey::Debug::SectionMapDebug);
    std::size_t frontier_total = 0;
    for (entt::entity entity : entities)
    {
        frontier_total += game.frontier(entity).size();
    }
    kvKey(LocKey::Debug::Cells, format("%zu", map.getCells().size()));
    kvKey(LocKey::Debug::MemoryCells,
          formatBytes(map.getCells().size() * sizeof(TerritoryCell)));
    kvKey(LocKey::Debug::FrontierTotal,
          Loc::fmt(LocKey::Debug::FrontierTotalValue, {{"count", std::to_string(frontier_total)}}));
    kvKey(LocKey::Debug::LiveEntities, format("%zu", entities.size()));

    section(LocKey::Debug::SectionEnvironment);
    kv("raylib", RAYLIB_VERSION);
    kv("Dear ImGui", IMGUI_VERSION);
    kvKey(LocKey::Debug::Compiler, compilerName());
    kv("Build", __DATE__ " " __TIME__);
    kvKey(LocKey::Debug::Architecture, architectureName());

    endPanel();
}

void DebugOverlay::onNationEliminated(const NationEliminated& /*event*/)
{
    ++eliminated;
}
