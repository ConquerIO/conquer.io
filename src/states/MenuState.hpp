#pragma once
#include <raylib.h>
#include "app/GameState.hpp"
#include "config/GameConfig.hpp"
#include "ecs/factories/MenuUiFactory.hpp"
#include "services/AppSettings.hpp"
#include "ui/UiLayout.hpp"
#include "ui/UiTheme.hpp"
#include <entt/entt.hpp>
#include <string>
#include <vector>

class MenuState : public GameState
{
    public:
        MenuState();
        ~MenuState() = default;

        void init() override;
        void handleInput() override;
        void update(float deltaTime) override;
        void render() override;

        void pause() override {}
        void resume() override {}

    private:
        UiLayout ui_layout;
        UiTheme ui_theme;

        // Menú principal, personalización y ajustes como entidades de un registry propio
        entt::registry ui;
        menu_ui::Handles handles;
        std::string initial_player_name;

        //bloquea las opciones mientras la ventana termina de cambiar de modo
        DisplayMode pending_display_mode = DisplayMode::Windowed;
        bool display_mode_locked = false;
        bool display_mode_target_applied = false;
        float display_mode_lock_timer = 0.0f;
        float display_mode_lock_elapsed = 0.0f;

        int selected_color;
        static constexpr int NUM_COLORS = 6;

        // funciones para sacar la textura del logotipo y fuente para el menu (desde resourcemanager)
        bool loadLogo();
        bool loadFontResource(const char* key, const char* relativePath);
        bool loadMenuFonts();
        bool loadMenuBackground();

        // escanear la carpeta maps/ para encontrar PNGs
        std::string assetPath(const std::string& relativePath) const;
        void scanAvailableMaps();

        // -- variables para el panel de personalizacion --
        GameConfig config;
        std::vector<std::string> available_maps;
        int selected_map_index = -1; // indice del mapa seleccionado en la lista (-1 = procedural)

        //limites para el numero de bots
        static constexpr std::size_t MIN_BOTS = 1;
        static constexpr std::size_t MAX_BOTS = 40;
        // límites enteros estrictos
        static constexpr std::size_t MIN_PLAYER_TROOPS = 100;
        static constexpr std::size_t MAX_PLAYER_TROOPS = 2000;
        static constexpr std::size_t MIN_BOT_TROOPS = 50;
        static constexpr std::size_t MAX_BOT_TROOPS = 1000;

        // Posiciones y contenido de los widgets para este frame
        void layoutUi();
        void syncUi();

        // submetodos para organizar el código
        void handleMainMenuInput();
        void handleCustomizationInput();
        void handleSettingsInput();
        void normalizeSteppers();
        void startGame();
        void renderMenuBackground();
        void renderLogo();
};
