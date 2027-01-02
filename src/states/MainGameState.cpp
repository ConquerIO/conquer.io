#include "states/MainGameState.hpp"
#include "states/MenuState.hpp"
#include "app/StateMachine.hpp"
#include "states/MenuState.hpp"
#include "ecs/components/game/Target.hpp"
#include <raylib.h>
#include "rlImGui.h"
#include "services/AudioManager.hpp"
#include "services/Localization.hpp"
#include "services/LocalizationKeys.hpp"
#include "services/ResourceManager.hpp"
#include "ui/UiSprites.hpp"
#include "ui/UiFonts.hpp"
#include "ecs/components/ui/Widget.hpp"
#include "ecs/factories/GameUiFactory.hpp"
#include "ecs/systems/ui/ToastSystem.hpp"
#include "ecs/systems/ui/UiCommands.hpp"
#include "ecs/systems/ui/UiInputSystem.hpp"
#include "ecs/systems/ui/UiLayoutSystem.hpp"
#include "ecs/systems/ui/UiRenderSystem.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{

constexpr float CAMERA_ZOOM_STEP = 1.15f;
constexpr float CAMERA_MIN_ZOOM = 0.5f;
constexpr float CAMERA_MAX_ZOOM = 10.0f;
constexpr float CAMERA_DRAG_THRESHOLD = 4.0f;

}

MainGameState::MainGameState(std::string playerName, Color playerColor, const GameConfig &config)
    : game(std::move(playerName), playerColor, config), config(config)
{
    // Suscripción a los eventos de la partida (se entregan al final de Match::update)
    entt::dispatcher& events = game.events();
    events.sink<AllianceEvent>().connect<&MainGameState::onAllianceEvent>(*this);
    events.sink<RecommendationEvent>().connect<&MainGameState::onRecommendationEvent>(*this);
    events.sink<MatchEnded>().connect<&MainGameState::onMatchEnded>(*this);
    events.sink<NationEliminated>().connect<&DebugOverlay::onNationEliminated>(debug_overlay);

    // Interfaz de la partida como entidades del registry de UI
    ui_handles = game_ui::create(ui, ui_theme);
    ui::showScreen(ui, game_ui::Toast, true);
    ui::showScreen(ui, game_ui::ZoomButtons, true);
}

MainGameState::~MainGameState()
{
}

void MainGameState::init()
{
    game.reset();
    UiSprites::load();
    map_renderer.reset();
    camera_zoom = 1.0f;
    camera_pan = Vector2{0.0f, 0.0f};
    dragging_camera = false;
    camera_drag_distance = 0.0f;
    closeContextMenu();
    cancelRecommendationSelection();
    ui::showScreen(ui, game_ui::Pause, false);
    ui::showScreen(ui, game_ui::QuitConfirm, false);
    ui::setHidden(ui, ui_handles.toast, true);
    end_sound_played = false;
    debug_overlay.resetMatchStats();
    AudioManager::play(Sfx::GameStart);
}

//helper del zoom de la camara
void MainGameState::applyZoomStep(float steps){
    camera_zoom *= std::pow(CAMERA_ZOOM_STEP, steps);
    camera_zoom = std::clamp(camera_zoom, CAMERA_MIN_ZOOM, CAMERA_MAX_ZOOM);
}

void MainGameState::handleQuitConfirmInput()
{
    const auto result = ui_input_system::processScreen(ui, game_ui::QuitConfirm, GetMousePosition(), true);

    bool cancel = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_Q);
    for (int action : result.actions)
    {
        if (action == game_ui::QuitConfirmYes)
        {
            // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
            state_machine->add_state(std::make_unique<MenuState>(), true);
            return;
        }
        if (action == game_ui::QuitCancel) cancel = true;
    }

    if (cancel)
    {
        ui::showScreen(ui, game_ui::QuitConfirm, false);
    }
}

void MainGameState::renderKeyHints()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    Font* regular = ResourceManager::getFont(UiFonts::Regular);
    const Font& font = regular ? *regular : GetFontDefault();

    const std::string text = Loc::tr(LocKey::Hud::KeyHints);
    const float size = 16.0f * ui_layout.scale;
    const Vector2 measure = MeasureTextEx(font, text.c_str(), size, 1.0f);

    const float margin = 24.0f * ui_layout.scale;
    const Rectangle slider = getAttackSliderBounds();
    const float x = static_cast<float>(GetScreenWidth()) - margin - measure.x;

    // Si no cabe a la derecha del slider de ataque, no se dibuja para no solaparlo.
    if (x < slider.x + slider.width + margin) return;

    const float y = slider.y + (slider.height - measure.y) * 0.5f;
    DrawTextEx(font, text.c_str(), Vector2{x, y}, size, 1.0f, ui_theme.textMuted);
}

void MainGameState::renderRecommendationPrompt()
{
    if (recommendation_bot == entt::null || !game.isAlliedBot(recommendation_bot)) return;

    Font* regular = ResourceManager::getFont(UiFonts::Regular);
    const Font& font = regular ? *regular : GetFontDefault();

    const std::string text = Loc::tr(LocKey::Recommendation::SelectPrompt);
    const std::string cancelHint = Loc::tr(LocKey::Recommendation::CancelHint);
    const float scale = ui_layout.scale;
    const float size = 22.0f * scale;
    const float hintSize = 16.0f * scale;
    const float gap = 4.0f * scale;
    const Vector2 measure = MeasureTextEx(font, text.c_str(), size, 1.0f);
    const Vector2 hintMeasure = MeasureTextEx(font, cancelHint.c_str(), hintSize, 1.0f);
    const float contentWidth = std::max(measure.x, hintMeasure.x);
    const float contentHeight = measure.y + gap + hintMeasure.y;
    const float paddingX = 20.0f * scale;
    const float paddingY = 10.0f * scale;
    const Rectangle panel{
        (static_cast<float>(GetScreenWidth()) - contentWidth) * 0.5f - paddingX,
        128.0f * scale - paddingY,
        contentWidth + paddingX * 2.0f,
        contentHeight + paddingY * 2.0f
    };

    DrawRectangleRounded(panel, 0.25f, 8, Fade(Color{24, 29, 36, 255}, 0.90f));
    DrawRectangleRoundedLines(panel, 0.25f, 8, Color{110, 140, 165, 255});
    const float textX = panel.x + (panel.width - measure.x) * 0.5f;
    const float textY = panel.y + paddingY;
    DrawTextEx(font, text.c_str(), Vector2{textX, textY}, size, 1.0f, RAYWHITE);
    const float hintX = panel.x + (panel.width - hintMeasure.x) * 0.5f;
    const float hintY = textY + measure.y + gap;
    DrawTextEx(font, cancelHint.c_str(), Vector2{hintX, hintY}, hintSize, 1.0f, Color{185, 200, 212, 255});
}

void MainGameState::handlePauseInput()
{
    const auto result = ui_input_system::processScreen(ui, game_ui::Pause, GetMousePosition(), true);

    bool resume = IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE);
    for (int action : result.actions)
    {
        if (action == game_ui::PauseExit)
        {
            // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
            state_machine->add_state(std::make_unique<MenuState>(), true);
            return;
        }
        if (action == game_ui::PauseResume) resume = true;
    }

    if (resume)
    {
        ui::showScreen(ui, game_ui::Pause, false);
    }
}

void MainGameState::handleInput()
{
    const int maxAttackPercent =static_cast<int>(game.maxAttackRatio() * 100.0f + 0.5f);
    if (attack_percent > maxAttackPercent) {
        attack_percent = maxAttackPercent;
    }

    if (IsKeyPressed(KEY_F1)) {
        debug_overlay.toggle();
    }

    if (game.isOver())
    {
        // Margen inicial para que una tecla o clic ya pulsado al perder no salte la pantalla.
        if (game_over_timer < GAME_OVER_INPUT_DELAY) return;

        if (GetKeyPressed() != 0
            || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
            || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
            state_machine->add_state(std::make_unique<MenuState>(), true);
        }
        return;
    }

    if(game.getWinner() != entt::null) {
        if (GetCharPressed() != 0) {
            this->state_machine->add_state(std::make_unique<MenuState>(), true);
        }
    }

    // Estado de la UI de este frame: posiciones, contenido y hover
    layoutUi();
    syncHud();
    // Con la pausa o la confirmación de salida abiertas, solo responden ellas
    int modalScreen = 0;
    if (ui::isScreenVisible(ui, game_ui::Pause)) modalScreen = game_ui::Pause;
    else if (ui::isScreenVisible(ui, game_ui::QuitConfirm)) modalScreen = game_ui::QuitConfirm;
    ui_input_system::updateHover(ui, GetMousePosition(), modalScreen);

    if (ui::isScreenVisible(ui, game_ui::Pause)) {
        handlePauseInput();
        return;
    }

    if (ui::isScreenVisible(ui, game_ui::QuitConfirm)) {
        handleQuitConfirmInput();
        return;
    }

    if (IsKeyPressed(KEY_P) && !contextMenuOpen() && game.getWinner() == entt::null)
    {
        openModal(game_ui::Pause, ui_handles.pauseResume);
        return;
    }

    if (IsKeyPressed(KEY_Q) && !contextMenuOpen() && game.getWinner() == entt::null)
    {
        // Por defecto queda seleccionada la opción segura (Cancelar)
        openModal(game_ui::QuitConfirm, ui_handles.quitNo);
        return;
    }

    if (handleAlliancePanelInput()) {
        return;
    }

    if (handleZoomButtonsInput()) {
        return;
    }

    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f)
    {
        applyZoomStep(wheel);
    }

    if (recommendation_bot != entt::null)
    {
        if (!game.isAlliedBot(recommendation_bot))
        {
            cancelRecommendationSelection();
        }
        else
        {
            handleRecommendationSelectionInput();
            return;
        }
    }

    if (!contextMenuOpen() && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        dragging_camera = true;
        camera_drag_distance = 0.0f;
    }

    if (dragging_camera && IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
    {
        const Vector2 delta = GetMouseDelta();
        const float zoom = buildMapCamera().zoom;
        if (zoom > 0.0f)
        {
            camera_pan.x -= delta.x / zoom;
            camera_pan.y -= delta.y / zoom;
        }
        camera_drag_distance += std::sqrt(delta.x * delta.x + delta.y * delta.y);
    }

    if (dragging_camera && IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
    {
        dragging_camera = false;
        if (camera_drag_distance < CAMERA_DRAG_THRESHOLD)
        {
            game.cancelPlayerAttack();
        }
    }

    if (game.getPhase() == GamePhase::SPAWN) {                                                                                      
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {                                                                                       
            const std::pair<int, int> targetCoordinates = getCellCoordinates(GetMousePosition());                                            
            const int column = targetCoordinates.first;                                                                                      
            const int row = targetCoordinates.second;                                                                                        
                                                                                                                                                
            if (column >= 0 && row >= 0) {                                                           
                game.setSpawnPreview(column + row * game.getMap().getWidth());                                                               
            }                                                                                                                                
        }                                                                                                                                    
        return;                                   
    }     

    const Vector2 mousePosition = GetMousePosition();
    const Rectangle slider = getAttackSliderBounds();

    // El menú contextual puede quedar encima del slider (si se abre cerca del
    // borde inferior): en ese caso el clic es para el menú, no para el slider.
    const bool pointerOnContextMenu = contextMenuOpen()
        && CheckCollisionPointRec(mousePosition, ui.get<UiRect>(ui_handles.menuPanel).bounds);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
        && !pointerOnContextMenu
        && CheckCollisionPointRec(mousePosition, slider))
    {
        dragging_attack_slider = true;
    }

    if (dragging_attack_slider && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        float ratio = (mousePosition.x - slider.x) / slider.width;
        if (ratio < 0.0f) ratio = 0.0f;

        const float maxRatio = game.maxAttackRatio();
        if (ratio > maxRatio) {
            ratio = maxRatio;
        }

        attack_percent = static_cast<int>(ratio * 100.0f + 0.5f);
        return;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        dragging_attack_slider = false;
    }

    if (contextMenuOpen()){
        syncContextMenu();
        const auto result = ui_input_system::processScreen(ui, game_ui::ContextMenu, GetMousePosition());

        for (int action : result.actions) {
            switch (action) {
                case game_ui::MenuAttack:    executeContextAttack(); break;
                case game_ui::MenuBoat:      executeContextBoat(); break;
                case game_ui::MenuObjective: executeContextObjective(); break;
                case game_ui::MenuDonate:    executeContextDonation(); break;
                case game_ui::MenuAlliance:  executeContextAlliance(); break;
            }
        }

        // Se cierra al pulsar fuera, con el clic derecho o con Escape
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (result.actions.empty() && !result.consumed) closeContextMenu();
        }
        else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_ESCAPE)) {
            closeContextMenu();
        }

        return;
    }

    if (IsKeyPressed(KEY_ESCAPE))
    {
        game.cancelPlayerAttack();
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        const std::pair<int, int> targetCoordinates = getCellCoordinates(GetMousePosition());
        const int column = targetCoordinates.first;
        const int row = targetCoordinates.second;
        if (column < 0 || row < 0) return;

        const TerritoryCell& cell = game.getMap().getCell(
            static_cast<std::size_t>(column), static_cast<std::size_t>(row));

        if (cell.isWater) return;
        //para que no se abra si se le da a él mismo
        if(cell.owner==game.getPlayer()){
            return;
        }

        //para la tierra normal nos expandimos solo con el click
        if (cell.owner == entt::null){
            entt::entity player = game.getPlayer();

            const bool sameLandmass =
                game.isNeutralLandReachableByLand(player, column, row);

            if (!sameLandmass) {
                if (game.canBoatToNeutral(player, column, row)) {
                    const int index = column
                        + row * static_cast<int>(game.getMap().getWidth());

                    context_boat_available = true;
                    openContextMenu(index);
                    AudioManager::play(Sfx::ContextMenu);
                }
                return;
            }

            if (!playerHasNeutralFrontier()){
                return;
            }
            const float ratio =static_cast<float>(attack_percent) / 100.0f;
            game.setPlayerTarget(Target::land(), ratio);
            AudioManager::play(Sfx::Attack);
            return;
        }

        const int index =column + row * static_cast<int>(game.getMap().getWidth());
        context_boat_available = game.canTravelByWater(game.getPlayer(), cell.owner);
        openContextMenu(index);
        AudioManager::play(Sfx::ContextMenu);
        
        return;
    }
}

bool MainGameState::playerHasNeutralFrontier() const
{
    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());

    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };

    for (const auto& cell : game.frontier(player)){
        for (int i = 0; i < 4; ++i){
            const int nx = cell.first + dx[i];
            const int ny = cell.second + dy[i];

            if (nx < 0 || ny < 0 || nx >= width || ny >= height){
                continue;
            }

            const TerritoryCell& neighbor = map.getCell(nx, ny);

            if (!neighbor.isWater && neighbor.owner == entt::null){
                return true;
            }
        }
    }

    return false;
}

bool MainGameState::playerIsAdjacentTo(entt::entity enemy) const
{
    if (enemy == entt::null) {
        return false;
    }

    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();

    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());

    const int dx[4] = { 0, 0, -1, 1 };
    const int dy[4] = { -1, 1, 0, 0 };

    for (const auto& cell : game.frontier(player)){
        for (int i = 0; i < 4; ++i){
            const int nx = cell.first + dx[i];
            const int ny = cell.second + dy[i];

            if (nx < 0 || ny < 0 || nx >= width || ny >= height){
                continue;
            }

            if (map.getCell(nx, ny).owner == enemy){
                return true;
            }
        }
    }

    return false;
}

bool MainGameState::isCellAttackable(int column, int row) const
{
    const Map& map = game.getMap();
    const int width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());

    if (column < 0 || row < 0 || column >= width || row >= height){
        return false;
    }

    const TerritoryCell& cell = map.getCell(column, row);
    entt::entity player = game.getPlayer();

    if (cell.isWater || cell.owner == player){
        return false;
    }

    //tierra
    if (cell.owner == entt::null){
        return playerHasNeutralFrontier();
    }

    //enemigo
    return playerIsAdjacentTo(cell.owner);
}

void MainGameState::executeContextDonation(){
    const int index = context_cell;
    if (index < 0) {
        closeContextMenu();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    const TerritoryCell& cell = game.getMap().getCell(column, row);

    entt::entity donador = game.getPlayer();
    entt::entity receiver = cell.owner;

    if (receiver == entt::null || receiver == donador) {
        closeContextMenu();
        return;
    }

    //la cantidad donada es la misma destinada al ataque
    const std::size_t donadorTroops = game.troops(donador);
    const std::size_t amount = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);

    //con una tropa no se puede donar para no morir
    if (donadorTroops <= 1 || amount == 0 || amount > donadorTroops) {
        closeContextMenu();
        return;
    }

    game.setTroops(donador, game.troops(donador) - amount);
    //no se limita al máximo ni se redondea
    game.setTroops(receiver, game.troops(receiver) + amount);
    closeContextMenu();
}

void MainGameState::executeContextAlliance(){
    const int index = context_cell;
    if (index < 0) {
        closeContextMenu();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    const TerritoryCell& cell = game.getMap().getCell(column, row);

    entt::entity player = game.getPlayer();
    entt::entity target = cell.owner;

    if (target == entt::null || target == player) {
        closeContextMenu();
        return;
    }

    //un bot tarda aprox 1 seg en responder
    const bool sent = game.getAlliances().sendRequest(
        player,
        target,
        game.getTime(),
        game.getTime() + 1.0f);

    if (sent) {
        showToast(Loc::fmt(LocKey::Alliance::ToastSent, {{"name", game.info(target).name}}));
    }

    closeContextMenu();
}

// Botones + y - de la cámara
bool MainGameState::handleZoomButtonsInput(){
    const auto result = ui_input_system::processScreen(ui, game_ui::ZoomButtons, GetMousePosition());
    for (int action : result.actions) {
        applyZoomStep(action == game_ui::ZoomIn ? 1.0f : -1.0f);
    }
    return !result.actions.empty();
}

bool MainGameState::handleAlliancePanelInput(){
    entt::entity player = game.getPlayer();
    entt::entity requester = entt::null;
    float expiresAt = 0.0f;

    if (!game.getAlliances().firstPendingTo(player, requester, expiresAt)){
        return false;
    }

    const auto result = ui_input_system::processScreen(ui, game_ui::AlliancePanel, GetMousePosition());
    for (int action : result.actions) {
        if (action == game_ui::AllianceAccept) {
            game.getAlliances().accept(player, requester, game.getTime());
            showToast(Loc::fmt(LocKey::Alliance::ToastAccepted, {{"name", game.info(requester).name}}));
            return true;
        }
        if (action == game_ui::AllianceReject) {
            game.getAlliances().reject(player, requester, game.getTime());
            showToast(Loc::fmt(LocKey::Alliance::ToastRejected, {{"name", game.info(requester).name}}));
            return true;
        }
    }

    // El clic dentro del panel no afecta a la jugabilidad
    return result.consumed;
}

// Posiciones de los widgets para el tamaño de ventana actual.
void MainGameState::layoutUi()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());
    ui_layout_system::update(ui, ui_layout, GetScreenWidth(), GetScreenHeight());
}

bool MainGameState::modalOpen() const
{
    return ui::isScreenVisible(ui, game_ui::Pause) || ui::isScreenVisible(ui, game_ui::QuitConfirm);
}

// Abre la pausa o la confirmación de salida con `selected` elegido para el teclado.
void MainGameState::openModal(int screen, entt::entity selected)
{
    cancelRecommendationSelection();
    ui::showScreen(ui, screen, true);
    ui::select(ui, selected);
    dragging_camera = false;
    dragging_attack_slider = false;
}

void MainGameState::cancelRecommendationSelection()
{
    recommendation_bot = entt::null;
}

void MainGameState::handleRecommendationSelectionInput()
{
    if (recommendation_bot == entt::null) return;

    if (IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        cancelRecommendationSelection();
        return;
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;

    const Vector2 mouse = GetMousePosition();
    if (CheckCollisionPointRec(mouse, getAttackSliderBounds())) return;

    const std::pair<int, int> coordinates = getCellCoordinates(mouse);
    const int column = coordinates.first;
    const int row = coordinates.second;
    if (column < 0 || row < 0) return;

    const TerritoryCell& cell = game.getMap().getCell(
        static_cast<std::size_t>(column), static_cast<std::size_t>(row));
    if (cell.isWater || cell.owner == entt::null) return;
    if (cell.owner == game.getPlayer() || cell.owner == recommendation_bot) return;
    if (!game.canRecommendAttack(recommendation_bot, cell.owner)) return;

    const entt::entity bot = recommendation_bot;
    if (!game.recommendAttack(bot, cell.owner)) return;

    const std::string botName = game.info(bot).name;
    const std::string targetName = game.info(cell.owner).name;
    cancelRecommendationSelection();
    showToast(Loc::fmt(LocKey::Recommendation::Sent, {{"bot", botName}, {"target", targetName}}));
}

bool MainGameState::contextMenuOpen() const
{
    return context_cell >= 0;
}

void MainGameState::openContextMenu(int cellIndex)
{
    context_cell = cellIndex;
    game_ui::placeContextMenu(ui, ui_handles, GetMousePosition(), GetScreenWidth(), GetScreenHeight());
    ui::showScreen(ui, game_ui::ContextMenu, true);
    layoutUi();
}

void MainGameState::closeContextMenu()
{
    context_cell = -1;
    ui::showScreen(ui, game_ui::ContextMenu, false);
}

// Contenido de los paneles que dependen del estado de la partida.
void MainGameState::syncHud()
{
    ui::showScreen(ui, game_ui::ZoomButtons, !game.isOver() && game.getWinner() == entt::null);

    // Solicitud de alianza pendiente para el jugador
    entt::entity player = game.getPlayer();
    entt::entity requester = entt::null;
    float expiresAt = 0.0f;
    const bool pending = game.getAlliances().firstPendingTo(player, requester, expiresAt);
    ui::showScreen(ui, game_ui::AlliancePanel, pending);
    if (!pending) return;

    const float remaining = std::max(0.0f, expiresAt - game.getTime());
    const std::size_t queued = game.getAlliances().countPendingTo(player);

    ui::setText(ui, ui_handles.allianceName, game.info(requester).name);
    ui::setText(ui, ui_handles.allianceTime, TextFormat("%.0f s", remaining));
    ui.get<UiProgress>(ui_handles.allianceProgress).value = std::max(0.0f, std::min(1.0f, remaining / 15.0f));
    ui::setText(ui, ui_handles.alliancePending,
                Loc::fmt(LocKey::Alliance::PendingCount, {{"count", std::to_string(queued)}}));
    ui::setHidden(ui, ui_handles.alliancePending, queued <= 1);
}

// Título y opciones disponibles del menú contextual para la celda elegida.
void MainGameState::syncContextMenu()
{
    const Map& map = game.getMap();
    const int width = static_cast<int>(map.getWidth());
    const int column = context_cell % width;
    const int row = context_cell / width;
    if (column < 0 || row < 0 || column >= width || row >= static_cast<int>(map.getHeight())) return;

    const TerritoryCell& cell = map.getCell(column, row);
    const entt::entity target = cell.owner;
    const entt::entity player = game.getPlayer();
    const AllianceManager& alliances = game.getAlliances();

    const bool alreadyAllied = target != entt::null && alliances.areAllied(player, target);
    const bool pending = target != entt::null && alliances.hasPendingFrom(player, target);
    const float cooldown = target != entt::null ? alliances.cooldownRemaining(player, target, game.getTime()) : 0.0f;
    const bool canAlly = target != entt::null && target != player && !alreadyAllied && !pending && cooldown <= 0.0f;

    std::string allyLabel = Loc::tr(LocKey::Context::Alliance);
    if (alreadyAllied) allyLabel = Loc::tr(LocKey::Alliance::StateAllied);
    else if (pending) allyLabel = Loc::tr(LocKey::Alliance::StatePending);
    else if (cooldown > 0.0f) {
        allyLabel = Loc::fmt(LocKey::Alliance::StateCooldown,
                             {{"seconds", std::to_string(static_cast<int>(std::ceil(cooldown)))}});
    }

    // La donación es lo mismo destinado al ataque; con una tropa no se puede donar para no morir
    const std::size_t donorTroops = game.troops(player);
    const std::size_t donation = static_cast<std::size_t>(static_cast<float>(donorTroops) * attack_percent / 100.0f);
    const bool canDonate = target != entt::null && target != player && donorTroops > 1 && donation > 0;
    const bool canAttack = attack_percent > 0 && isCellAttackable(column, row);
    const bool canObjective = game.isAlliedBot(target);

    ui::setText(ui, ui_handles.menuTitle, target == entt::null ? Loc::tr(LocKey::Context::Land) : game.info(target).name);
    ui::setText(ui, ui_handles.menuAlliance, allyLabel);
    ui::setEnabled(ui, ui_handles.menuAttack, canAttack);
    ui::setEnabled(ui, ui_handles.menuBoat, context_boat_available);
    ui::setEnabled(ui, ui_handles.menuObjective, canObjective);
    ui::setEnabled(ui, ui_handles.menuDonate, canDonate);
    ui::setEnabled(ui, ui_handles.menuAlliance, canAlly);
}

void MainGameState::showToast(const std::string& message){
    toast_system::show(ui, ui_handles.toast, message);
}

void MainGameState::executeContextBoat(){
    const int index = context_cell;
    if (index < 0) {
        closeContextMenu();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    if (column < 0 || row < 0
        || column >= width
        || row >= static_cast<int>(game.getMap().getHeight())) {
        closeContextMenu();
        return;
    }

    const TerritoryCell& cell = game.getMap().getCell(column, row);
    entt::entity player = game.getPlayer();
    const unsigned long boatTroops = static_cast<unsigned long>(
        static_cast<float>(game.troops(player))
        * static_cast<float>(attack_percent) / 100.0f);

    const bool launched = cell.owner != entt::null
        ? game.spawnBoat(player, cell.owner, boatTroops)
        : game.spawnBoatToNeutral(player, column, row, boatTroops);

    if (launched) {
        AudioManager::play(Sfx::ContextMenu);
        // Se mantiene el menú abierto para poder lanzar varios barcos
        // contra el mismo enemigo o isla sin volver a abrirlo.
        return;
    }

    closeContextMenu();
}

void MainGameState::executeContextObjective()
{
    const int index = context_cell;
    if (index < 0) {
        closeContextMenu();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;
    if (column < 0 || row < 0 || column >= width || row >= static_cast<int>(game.getMap().getHeight())) {
        closeContextMenu();
        return;
    }

    const TerritoryCell& cell = game.getMap().getCell(column, row);
    const entt::entity bot = cell.owner;
    if (!game.isAlliedBot(bot)) {
        closeContextMenu();
        return;
    }

    closeContextMenu();
    recommendation_bot = bot;
    dragging_camera = false;
    dragging_attack_slider = false;
}

void MainGameState::executeContextAttack()
{
    const int index = context_cell;
    if (index < 0) {
        closeContextMenu();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    if (attack_percent <= 0 || !isCellAttackable(column, row)){
        closeContextMenu();
        return;
    }

    const TerritoryCell& cell = game.getMap().getCell(column, row);
    const float ratio = std::min(static_cast<float>(attack_percent) / 100.0f, game.maxAttackRatio());

    //si ya hay un ataque en curso se cancela
    if (!game.attack(game.getPlayer()).target.isNone()){
        game.cancelPlayerAttack();
    }

    if (cell.owner == entt::null){
        game.setPlayerTarget(Target::land(), ratio);
        AudioManager::play(Sfx::Attack);
    }
    else if (cell.owner != game.getPlayer()){
        game.setPlayerTarget(Target::enemy(cell.owner), ratio);
        AudioManager::play(Sfx::Attack);
    }

    closeContextMenu();
}

void MainGameState::update(float deltaTime)
{
    if (modalOpen()) return;

    // Los eventos de la partida llegan durante update() a onAllianceEvent/onMatchEnded.
    game.update(deltaTime);

    if (recommendation_bot != entt::null
        && (game.isOver() || game.getWinner() != entt::null
            || !game.isAlliedBot(recommendation_bot)))
    {
        cancelRecommendationSelection();
    }

    const int maxAttackPercent =static_cast<int>(game.maxAttackRatio() * 100.0f + 0.5f);
    if (attack_percent > maxAttackPercent) {
        attack_percent = maxAttackPercent;
    }

    if (game.isOver()) game_over_timer += deltaTime;

    toast_system::update(ui, deltaTime);
}

// Avisos de alianza que afectan al jugador.
void MainGameState::onAllianceEvent(const AllianceEvent& event)
{
    switch (event.type){
        case AllianceEvent::Type::Accepted:
            showToast(Loc::fmt(LocKey::Alliance::EventAccepted, {{"name", event.otherName}}));
            break;
        case AllianceEvent::Type::Rejected:
            showToast(Loc::fmt(LocKey::Alliance::EventRejected, {{"name", event.otherName}}));
            break;
        case AllianceEvent::Type::Broken:
            showToast(Loc::fmt(LocKey::Alliance::EventBroken, {{"name", event.otherName}}));
            break;
    }
}

void MainGameState::onRecommendationEvent(const RecommendationEvent& event)
{
    switch (event.type) {
        case RecommendationEvent::Type::Accepted:
            showToast(Loc::fmt(LocKey::Recommendation::Accepted,
                               {{"bot", event.botName}, {"target", event.targetName}}));
            break;
        case RecommendationEvent::Type::Rejected:
            showToast(Loc::fmt(LocKey::Recommendation::Rejected, {{"bot", event.botName}}));
            break;
        case RecommendationEvent::Type::Invalid:
            showToast(Loc::fmt(LocKey::Recommendation::Invalid, {{"target", event.targetName}}));
            break;
    }
}

// El sonido de fin de partida suena una sola vez al aparecer la pantalla.
void MainGameState::onMatchEnded(const MatchEnded& event)
{
    if (end_sound_played) return;

    AudioManager::play(event.result == MatchEnded::Result::Defeat ? Sfx::GameOver : Sfx::Winner);
    end_sound_played = true;
}

void MainGameState::render()
{
    BeginDrawing();
    ClearBackground(Color{24, 29, 36, 255});

    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const bool gameOver = game.isOver();
    const auto winner = game.getWinner();
    map_camera = buildMapCamera();
    map_renderer.draw(game, map_camera);
    hud.drawTerritoryLabels(game, map_camera, screenWidth, screenHeight);
    if (game.getPhase() == GamePhase::SPAWN) {
        map_renderer.drawSpawnPreview(game, map_camera);
    }

    // El HUD se dibuja después del mapa para quedar siempre por encima de la cámara.
    hud.drawTopBar(game, screenWidth);
    if (game.getPhase() == GamePhase::PLAYING) {
        hud.drawPlayingPanels(game, screenWidth);
        hud.drawAttackSlider(game, getAttackSliderBounds(), attack_percent);
    }

    layoutUi();
    syncHud();

    if (game.getPhase() == GamePhase::PLAYING && !gameOver && winner == entt::null && contextMenuOpen()){
        syncContextMenu();
        ui_render_system::drawScreen(ui, game_ui::ContextMenu, ui_theme, ui_layout.scale);
    }

    ui_render_system::drawScreen(ui, game_ui::AlliancePanel, ui_theme, ui_layout.scale);
    if (!gameOver && winner == entt::null) {
        ui_render_system::drawScreen(ui, game_ui::ZoomButtons, ui_theme, ui_layout.scale);
        renderKeyHints();
    }
    ui_render_system::drawScreen(ui, game_ui::Toast, ui_theme, ui_layout.scale);
    renderRecommendationPrompt();

    hud.drawEndScreen(game, game_over_timer, screenWidth, screenHeight);

    ui_render_system::drawScreen(ui, game_ui::Pause, ui_theme, ui_layout.scale);
    ui_render_system::drawScreen(ui, game_ui::QuitConfirm, ui_theme, ui_layout.scale);

    //se dibuja la interfaz de debug
    if (debug_overlay.isVisible()) {
        rlImGuiBegin();
        debug_overlay.draw(game, config, GetFrameTime());
        rlImGuiEnd();
    }

    EndDrawing();
}

Rectangle MainGameState::getMapBounds() const
{
    const float availableWidth = static_cast<float>(std::max(1, GetScreenWidth() - 48));
    const float availableHeight = static_cast<float>(std::max(1, GetScreenHeight() - 212));
    const Map& map = game.getMap();
    const float mapColumns = static_cast<float>(map.getWidth());
    const float mapRows = static_cast<float>(map.getHeight());
    const float cellSize = std::min(availableWidth / mapColumns,
                                   availableHeight / mapRows);
    const float mapWidth = cellSize * mapColumns;
    const float mapHeight = cellSize * mapRows;

    return Rectangle{
        24.0f + (availableWidth - mapWidth) / 2.0f,
        124.0f + (availableHeight - mapHeight) / 2.0f,
        mapWidth,
        mapHeight
    };
}

Camera2D MainGameState::buildMapCamera() const
{
    const Rectangle bounds = getMapBounds();
    const Map& map = game.getMap();

    Camera2D camera{};
    camera.offset = Vector2{
        bounds.x + bounds.width / 2.0f,
        bounds.y + bounds.height / 2.0f
    };
    camera.target = Vector2{
        static_cast<float>(map.getWidth()) / 2.0f + camera_pan.x,
        static_cast<float>(map.getHeight()) / 2.0f + camera_pan.y
    };
    camera.rotation = 0.0f;
    const float fitZoom = std::min(
        bounds.width / static_cast<float>(map.getWidth()),
        bounds.height / static_cast<float>(map.getHeight()));
    camera.zoom = fitZoom * camera_zoom;
    return camera;
}

Rectangle MainGameState::getAttackSliderBounds() const
{
    const float width = std::min(460.0f, static_cast<float>(GetScreenWidth()) - 96.0f);
    const float height = 34.0f;
    return Rectangle{
        (static_cast<float>(GetScreenWidth()) - width) / 2.0f,
        static_cast<float>(GetScreenHeight()) - 52.0f,
        width,
        height
    };
}

std::pair<int, int> MainGameState::getCellCoordinates(Vector2 position) const
{
    // La cámara del mapa define la conversión de pantalla a celdas.
    const Vector2 world = GetScreenToWorld2D(position, buildMapCamera());
    const Map& map = game.getMap();

    if (world.x < 0.0f || world.y < 0.0f
        || world.x >= static_cast<float>(map.getWidth())
        || world.y >= static_cast<float>(map.getHeight()))
    {
        return {-1, -1};
    }

    return {static_cast<int>(world.x), static_cast<int>(world.y)};
}