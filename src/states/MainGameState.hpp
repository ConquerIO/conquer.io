#pragma once
#include "app/GameState.hpp"
#include "match/Match.hpp"
#include "config/GameConfig.hpp"
#include "render/DebugOverlay.hpp"
#include "render/Hud.hpp"
#include "render/MapRenderer.hpp"
#include "ecs/factories/GameUiFactory.hpp"
#include "ui/UiLayout.hpp"
#include "ui/UiTheme.hpp"
#include <raylib.h>
#include <string>
#include <entt/entt.hpp>
#include <vector>

class MainGameState : public GameState
{
    public:
        MainGameState(std::string playerName, Color playerColor, const GameConfig &config);
        ~MainGameState() override;

        void init() override;
        void handleInput() override;
        void update(float deltaTime) override;
        void render() override;

        void pause() override {};
        void resume() override {};
        

    
    private:
        Rectangle getMapBounds() const;
        Rectangle getAttackSliderBounds() const;
        std::pair<int, int> getCellCoordinates(Vector2 position) const;
        Camera2D buildMapCamera() const;

        Match game;
        Camera2D map_camera{};
        MapRenderer map_renderer;
        Hud hud;
        float camera_zoom = 1.0f;
        Vector2 camera_pan{0.0f, 0.0f};
        bool dragging_camera = false;
        float camera_drag_distance = 0.0f;
        int attack_percent = 100;
        bool dragging_attack_slider = false;

        GameConfig config;
        float game_over_timer = 0.0f;
        bool end_sound_played = false; //para que Game Over / Winner suenen una sola vez

        DebugOverlay debug_overlay;

        //funciones aux para el menu
        bool isCellAttackable(int column, int row) const;
        bool playerHasNeutralFrontier() const;
        bool playerIsAdjacentTo(entt::entity enemy) const;
        void executeContextAttack();
        void executeContextBoat();
        void executeContextObjective();
        void executeContextDonation();
        void executeContextAlliance();
        

        // Interfaz de la partida (pausa, salir, zoom, alianzas, avisos y menú
        // contextual) como entidades de un registry propio.
        entt::registry ui;
        game_ui::Handles ui_handles;
        UiLayout ui_layout;
        UiTheme ui_theme;
        void layoutUi();
        void syncHud();
        bool modalOpen() const;
        void openModal(int screen, entt::entity selected);

        bool handleAlliancePanelInput();
        bool handleZoomButtonsInput();
        void applyZoomStep(float steps);
        void handleQuitConfirmInput();
        void handlePauseInput();

        void renderKeyHints();

        void renderRecommendationPrompt();

        // Suscriptores de los eventos de la partida
        void onAllianceEvent(const AllianceEvent& event);
        void onRecommendationEvent(const RecommendationEvent& event);
        void onMatchEnded(const MatchEnded& event);

        void showToast(const std::string& message);

        // Menú contextual sobre una celda del mapa (-1 = cerrado)
        int context_cell = -1;
        bool context_boat_available = false;
        bool contextMenuOpen() const;
        void openContextMenu(int cellIndex);
        void closeContextMenu();
        void syncContextMenu();

        entt::entity recommendation_bot = entt::null;
        void handleRecommendationSelectionInput();
        void cancelRecommendationSelection();
};