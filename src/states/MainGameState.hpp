#pragma once
#include "app/GameState.hpp"
#include "match/Match.hpp"
#include "config/GameConfig.hpp"
#include "render/DebugOverlay.hpp"
#include "render/Hud.hpp"
#include "render/MapRenderer.hpp"
#include "ui/ContextMenu.hpp"
#include "ui/UiLayout.hpp"
#include "ui/UiTheme.hpp"
#include "ui/UiWidgets.hpp"
#include <raylib.h>
#include <string>
#include <iostream>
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

        void pause(){};
        void resume(){};
        

    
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
        void executeContextDonation();
        void executeContextAlliance();
        

        //panel de la solicitud de una alianza
        Rectangle alliance_panel_rect{};
        Rectangle alliance_accept_rect{};
        Rectangle alliance_reject_rect{};
        void updateAlliancePanelLayout();
        bool handleAlliancePanelInput();
        void renderAlliancePanel();

         //botones de zoom de la camara
        Rectangle zoom_plus_rect{};
        Rectangle zoom_minus_rect{};
        void updateZoomButtonsLayout();
        bool handleZoomButtonsInput();
        void renderZoomButtons();
        void applyZoomStep(float steps);

        //confirmacion para abandonar la partida (tecla Q)
        bool show_quit_confirm = false;
        int quit_selected = 1; // 0 = Abandonar, 1 = Cancelar (por defecto, la opción segura)
        UiLayout ui_layout;
        UiTheme ui_theme;
        Button quit_yes_button;
        Button quit_no_button;
        Rectangle quit_panel_rect{};
        void updateQuitConfirmLayout();
        void handleQuitConfirmInput();
        void renderQuitConfirm();

        void renderKeyHints();

        // Suscriptores de los eventos de la partida
        void onAllianceEvent(const AllianceEvent& event);
        void onMatchEnded(const MatchEnded& event);

        //pausa de la partida (tecla P)
        bool show_pause = false;
        Button pause_resume_button;
        Button pause_exit_button;
        int pause_selected = 0; // 0 = Reanudar, 1 = Salir
        Rectangle pause_panel_rect{};
        void updatePauseLayout();
        void handlePauseInput();
        void renderPause();

        std::string alliance_toast;
        float alliance_toast_timer = 0.0f;
        void showAllianceToast(const std::string& message);
        void renderAllianceToast();

        ContextMenu context_menu;
        bool context_boat_available = false;
};