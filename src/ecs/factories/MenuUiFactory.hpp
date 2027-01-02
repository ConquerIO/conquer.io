#pragma once
#include "ui/UiTheme.hpp"
#include <entt/entt.hpp>
#include <string>
#include <vector>

// Menú principal, personalización de partida y ajustes como entidades de UI.
namespace menu_ui {

enum Screen : int {
    Main = 1,
    Customization,
    Settings,
};

enum Action : int {
    CreateGame = 1,
    OpenSettings,
    ExitGame,
    MapProcedural,
    MapFromFile,
    CustomizationBack,
    Play,
    SettingsBack,
    MapFileFirst = 100,      // + índice del mapa
    DifficultyFirst = 200,   // + índice de la dificultad
    DisplayModeFirst = 300,  // + índice del modo de pantalla
    LanguageFirst = 400,     // + índice del idioma en Loc::languages()
};

constexpr int MAX_MAP_FILES = 6;
constexpr int DIFFICULTY_COUNT = 5;
constexpr int DISPLAY_MODE_COUNT = 3;

// Widgets que el estado lee o actualiza.
struct Handles {
    entt::entity nameField = entt::null;
    entt::entity colorSwatch = entt::null;
    entt::entity colorHint = entt::null;
    entt::entity createButton = entt::null;

    entt::entity mapProcedural = entt::null;
    entt::entity mapFromFile = entt::null;
    std::vector<entt::entity> mapFiles;
    entt::entity difficulties[DIFFICULTY_COUNT]{};
    entt::entity playerTroops = entt::null;
    entt::entity botTroops = entt::null;
    entt::entity botCount = entt::null;

    entt::entity displayModes[DISPLAY_MODE_COUNT]{};
    entt::entity applyingLabel = entt::null;
    entt::entity soundSlider = entt::null;
    entt::entity soundValue = entt::null;
    entt::entity languageDropdown = entt::null;
};

struct Limits {
    std::size_t minPlayerTroops, maxPlayerTroops;
    std::size_t minBotTroops, maxBotTroops;
    std::size_t minBots, maxBots;
};

// `mapNames`: nombres de los mapas disponibles (como mucho MAX_MAP_FILES).
Handles create(entt::registry& registry, const UiTheme& theme, const std::string& playerName,
               const std::vector<std::string>& mapNames, const Limits& limits);

} // namespace menu_ui
