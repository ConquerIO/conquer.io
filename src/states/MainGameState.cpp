#include "states/MainGameState.hpp"
#include "states/MenuState.hpp"
#include "app/StateMachine.hpp"
#include "states/MenuState.hpp"
#include "ecs/components/game/Target.hpp"
#include <raylib.h>
#include "rlImGui.h"
#include "services/AudioManager.hpp"
#include "services/ResourceManager.hpp"
#include "ui/UiSprites.hpp"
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

const char* const MENU_FONT_REGULAR_KEY = "menu.font.regular";
const char* const MENU_FONT_BOLD_KEY = "menu.font.bold";

// Controles que se muestran en la pantalla de pausa: tecla y descripción.
struct ControlHint { const char* key; const char* description; };
constexpr ControlHint PAUSE_CONTROLS[] = {
    {"P",     "Pausar / continuar"},
    {"Q",     "Abandonar la partida"},
    {"Rueda", "Zoom del mapa"},
    {"ESC",   "Cancelar el ataque"},
    {"F1",    "Panel de debug"},
    {"F2",    "Silenciar el audio"},
};
}

MainGameState::MainGameState(std::string playerName, Color playerColor, const GameConfig &config)
    : game(std::move(playerName), playerColor, config), config(config)
{
    // Suscripción a los eventos de la partida (se entregan al final de Match::update)
    entt::dispatcher& events = game.events();
    events.sink<AllianceEvent>().connect<&MainGameState::onAllianceEvent>(*this);
    events.sink<MatchEnded>().connect<&MainGameState::onMatchEnded>(*this);
    events.sink<NationEliminated>().connect<&DebugOverlay::onNationEliminated>(debug_overlay);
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
    context_menu.close();
    end_sound_played = false;
    debug_overlay.resetMatchStats();
    AudioManager::play(Sfx::GameStart);
}

//helper del zoom de la camara
void MainGameState::applyZoomStep(float steps){
    camera_zoom *= std::pow(CAMERA_ZOOM_STEP, steps);
    camera_zoom = std::clamp(camera_zoom, CAMERA_MIN_ZOOM, CAMERA_MAX_ZOOM);
}

void MainGameState::updateQuitConfirmLayout()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    quit_panel_rect = ui_layout.rect(660.0f, 400.0f, 600.0f, 280.0f);
    quit_yes_button.bounds = ui_layout.rect(700.0f, 590.0f, 240.0f, 56.0f);
    quit_no_button.bounds = ui_layout.rect(980.0f, 590.0f, 240.0f, 56.0f);

    quit_yes_button.label = "Abandonar";
    quit_yes_button.style = ButtonStyle::Primary;
    quit_yes_button.fontSize = ui_theme.smallButtonFontSize;
    quit_no_button.label = "Cancelar";
    quit_no_button.style = ButtonStyle::Secondary;
    quit_no_button.fontSize = ui_theme.smallButtonFontSize;
}

void MainGameState::handleQuitConfirmInput()
{
    updateQuitConfirmLayout();

    const Vector2 mouse = GetMousePosition();
    quit_yes_button.update(mouse);
    quit_no_button.update(mouse);

    // Selección con teclado: Tab/arriba/abajo alternan, izquierda/derecha eligen directamente.
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))
    {
        quit_selected = 1 - quit_selected;
    }
    if (IsKeyPressed(KEY_LEFT))  quit_selected = 0;
    if (IsKeyPressed(KEY_RIGHT)) quit_selected = 1;

    // El ratón también mueve la selección para que ambos métodos convivan.
    if (quit_yes_button.hovered) quit_selected = 0;
    if (quit_no_button.hovered)  quit_selected = 1;

    const bool enterPressed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    const bool confirm = quit_yes_button.clicked || (enterPressed && quit_selected == 0);
    const bool cancel = quit_no_button.clicked || (enterPressed && quit_selected == 1)
                        || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_Q);

    if (confirm)
    {
        // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
        state_machine->add_state(std::make_unique<MenuState>(), true);
        return;
    }

    if (cancel)
    {
        show_quit_confirm = false;
        quit_selected = 1;
    }
}

void MainGameState::renderQuitConfirm()
{
    updateQuitConfirmLayout();

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
    DrawRectangleRec(quit_panel_rect, ui_theme.panel);
    DrawRectangleLinesEx(quit_panel_rect, std::max(1.0f, ui_layout.scale), ui_theme.border);

    Font* bold = ResourceManager::getFont(MENU_FONT_BOLD_KEY);
    Font* regular = ResourceManager::getFont(MENU_FONT_REGULAR_KEY);
    const Font& titleFont = bold ? *bold : GetFontDefault();
    const Font& textFont = regular ? *regular : GetFontDefault();

    const float titleSize = 32.0f * ui_layout.scale;
    const char* title = "¿Abandonar la partida?";
    const Vector2 titleMeasure = MeasureTextEx(titleFont, title, titleSize, 1.0f);
    DrawTextEx(titleFont, title,
        Vector2{quit_panel_rect.x + (quit_panel_rect.width - titleMeasure.x) * 0.5f,
                quit_panel_rect.y + 40.0f * ui_layout.scale},
        titleSize, 1.0f, ui_theme.text);

    const float textSize = 20.0f * ui_layout.scale;
    const char* text = "Se perderá el progreso actual";
    const Vector2 textMeasure = MeasureTextEx(textFont, text, textSize, 1.0f);
    DrawTextEx(textFont, text,
        Vector2{quit_panel_rect.x + (quit_panel_rect.width - textMeasure.x) * 0.5f,
                quit_panel_rect.y + 110.0f * ui_layout.scale},
        textSize, 1.0f, ui_theme.textMuted);

    quit_yes_button.draw(ui_theme, ui_layout.scale, &titleFont);
    quit_no_button.draw(ui_theme, ui_layout.scale, &titleFont);

    // Marco de la opción seleccionada con el teclado.
    const Rectangle& sel = quit_selected == 0 ? quit_yes_button.bounds : quit_no_button.bounds;
    const float pad = 4.0f * ui_layout.scale;
    DrawRectangleLinesEx(Rectangle{sel.x - pad, sel.y - pad, sel.width + 2 * pad, sel.height + 2 * pad},
                         std::max(2.0f, 2.0f * ui_layout.scale), ui_theme.text);
}

void MainGameState::renderKeyHints()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    Font* regular = ResourceManager::getFont(MENU_FONT_REGULAR_KEY);
    const Font& font = regular ? *regular : GetFontDefault();

    const char* text = "P Pausa  -  Q Salir  -  Rueda Zoom  -  F1 Debug  -  F2 Silencio";
    const float size = 16.0f * ui_layout.scale;
    const Vector2 measure = MeasureTextEx(font, text, size, 1.0f);

    const float margin = 24.0f * ui_layout.scale;
    const Rectangle slider = getAttackSliderBounds();
    const float x = static_cast<float>(GetScreenWidth()) - margin - measure.x;

    // Si no cabe a la derecha del slider de ataque, no se dibuja para no solaparlo.
    if (x < slider.x + slider.width + margin) return;

    const float y = slider.y + (slider.height - measure.y) * 0.5f;
    DrawTextEx(font, text, Vector2{x, y}, size, 1.0f, ui_theme.textMuted);
}

void MainGameState::updatePauseLayout()
{
    ui_layout.update(GetScreenWidth(), GetScreenHeight());

    pause_panel_rect = ui_layout.rect(660.0f, 300.0f, 600.0f, 480.0f);
    pause_resume_button.bounds = ui_layout.rect(700.0f, 690.0f, 240.0f, 56.0f);
    pause_exit_button.bounds = ui_layout.rect(980.0f, 690.0f, 240.0f, 56.0f);
    pause_resume_button.label = "Continuar";
    pause_resume_button.style = ButtonStyle::Primary;
    pause_resume_button.fontSize = ui_theme.smallButtonFontSize;
    pause_exit_button.label = "Salir del juego";
    pause_exit_button.style = ButtonStyle::Secondary;
    pause_exit_button.fontSize = ui_theme.smallButtonFontSize;
}

void MainGameState::handlePauseInput()
{
    updatePauseLayout();

    const Vector2 mouse = GetMousePosition();
    pause_resume_button.update(mouse);
    pause_exit_button.update(mouse);

    // Selección con teclado: Tab/arriba/abajo alternan, izquierda/derecha eligen directamente.
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))
    {
        pause_selected = 1 - pause_selected;
    }
    if (IsKeyPressed(KEY_LEFT))  pause_selected = 0;
    if (IsKeyPressed(KEY_RIGHT)) pause_selected = 1;

    if (pause_resume_button.hovered) pause_selected = 0;
    if (pause_exit_button.hovered)   pause_selected = 1;

    const bool enterPressed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    const bool resume = pause_resume_button.clicked
                        || (enterPressed && pause_selected == 0)
                        || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE);
    const bool exitGame = pause_exit_button.clicked || (enterPressed && pause_selected == 1);

    if (exitGame)
    {
        // Vuelve al menú inicial; la partida actual se destruye al reemplazar el estado.
        state_machine->add_state(std::make_unique<MenuState>(), true);
        return;
    }

    if (resume)
    {
        show_pause = false;
        pause_selected = 0;
    }
}

void MainGameState::renderPause()
{
    updatePauseLayout();

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
    DrawRectangleRec(pause_panel_rect, ui_theme.panel);
    DrawRectangleLinesEx(pause_panel_rect, std::max(1.0f, ui_layout.scale), ui_theme.border);

    Font* bold = ResourceManager::getFont(MENU_FONT_BOLD_KEY);
    Font* regular = ResourceManager::getFont(MENU_FONT_REGULAR_KEY);
    const Font& titleFont = bold ? *bold : GetFontDefault();
    const Font& textFont = regular ? *regular : GetFontDefault();

    const float titleSize = 32.0f * ui_layout.scale;
    const char* title = "PAUSA";
    const Vector2 titleMeasure = MeasureTextEx(titleFont, title, titleSize, 1.0f);
    DrawTextEx(titleFont, title,
        Vector2{pause_panel_rect.x + (pause_panel_rect.width - titleMeasure.x) * 0.5f,
                pause_panel_rect.y + 40.0f * ui_layout.scale},
        titleSize, 1.0f, ui_theme.text);

    const float textSize = 20.0f * ui_layout.scale;
    const char* text = "La partida está detenida";
    const Vector2 textMeasure = MeasureTextEx(textFont, text, textSize, 1.0f);
    DrawTextEx(textFont, text,
        Vector2{pause_panel_rect.x + (pause_panel_rect.width - textMeasure.x) * 0.5f,
                pause_panel_rect.y + 110.0f * ui_layout.scale},
        textSize, 1.0f, ui_theme.textMuted);

    // Listado de controles: tecla (en negrita) y su descripción.
    const float sectionSize = 22.0f * ui_layout.scale;
    const char* section = "CONTROLES";
    const Vector2 sectionMeasure = MeasureTextEx(titleFont, section, sectionSize, 1.0f);
    DrawTextEx(titleFont, section,
        Vector2{pause_panel_rect.x + (pause_panel_rect.width - sectionMeasure.x) * 0.5f,
                pause_panel_rect.y + 150.0f * ui_layout.scale},
        sectionSize, 1.0f, ui_theme.text);

    const float rowSize = 20.0f * ui_layout.scale;
    const float rowStep = 32.0f * ui_layout.scale;
    const float keyX = pause_panel_rect.x + 140.0f * ui_layout.scale;
    const float descX = pause_panel_rect.x + 270.0f * ui_layout.scale;
    float rowY = pause_panel_rect.y + 195.0f * ui_layout.scale;
    for (const ControlHint& hint : PAUSE_CONTROLS)
    {
        DrawTextEx(titleFont, hint.key, Vector2{keyX, rowY}, rowSize, 1.0f, ui_theme.text);
        DrawTextEx(textFont, hint.description, Vector2{descX, rowY}, rowSize, 1.0f, ui_theme.textMuted);
        rowY += rowStep;
    }

    pause_resume_button.draw(ui_theme, ui_layout.scale, &titleFont);
    pause_exit_button.draw(ui_theme, ui_layout.scale, &titleFont);

    // Marco de la opción seleccionada con el teclado.
    const Rectangle& sel = pause_selected == 0 ? pause_resume_button.bounds : pause_exit_button.bounds;
    const float pad = 4.0f * ui_layout.scale;
    DrawRectangleLinesEx(Rectangle{sel.x - pad, sel.y - pad, sel.width + 2 * pad, sel.height + 2 * pad},
                         std::max(2.0f, 2.0f * ui_layout.scale), ui_theme.text);
}

void MainGameState::handleInput()
{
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

    if (show_pause) {
        handlePauseInput();
        return;
    }

    if (show_quit_confirm) {
        handleQuitConfirmInput();
        return;
    }

    if (IsKeyPressed(KEY_P) && !context_menu.isOpen() && game.getWinner() == entt::null)
    {
        show_pause = true;
        pause_selected = 0;
        dragging_camera = false;
        dragging_attack_slider = false;
        return;
    }

    if (IsKeyPressed(KEY_Q) && !context_menu.isOpen() && game.getWinner() == entt::null)
    {
        show_quit_confirm = true;
        quit_selected = 1;
        dragging_camera = false;
        dragging_attack_slider = false;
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

    if (!context_menu.isOpen() && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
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

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
        && CheckCollisionPointRec(mousePosition, slider))
    {
        dragging_attack_slider = true;
    }

    if (dragging_attack_slider && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        float ratio = (mousePosition.x - slider.x) / slider.width;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        attack_percent = static_cast<int>(ratio * 100.0f + 0.5f);
        return;
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        dragging_attack_slider = false;
    }

    if (context_menu.isOpen()){
        const int index = context_menu.getCellIndex();
        const int width = static_cast<int>(game.getMap().getWidth());

        const int column = index % width;
        const int row = index / width;

        const TerritoryCell& cell = game.getMap().getCell(column, row);
        entt::entity targetEntity = cell.owner;
        entt::entity player = game.getPlayer();
        const AllianceManager& alliances = game.getAlliances();

        const bool alreadyAllied =targetEntity != entt::null && alliances.areAllied(player, targetEntity);
        const bool pending =targetEntity != entt::null && alliances.hasPendingFrom(player, targetEntity);
        const float cooldown =targetEntity != entt::null? alliances.cooldownRemaining(player, targetEntity, game.getTime()): 0.0f;
        const bool canAlly =targetEntity != entt::null&& targetEntity != player&& !alreadyAllied&& !pending&& cooldown <= 0.0f;

        //la donacion es lo mismo destinado al ataque
        const std::size_t donadorTroops = game.troops(player);
        const std::size_t donation = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);

        const bool canAttack =(attack_percent > 0) && isCellAttackable(column, row);
        const bool canDonate =cell.owner != entt::null && cell.owner != player&& donadorTroops > 1 && donation > 0;
        const bool canAttackByBoat = context_boat_available;

        const ContextMenu::Action action =context_menu.handleInput(canAttack, canAttackByBoat, canDonate, canAlly);

        if (action == ContextMenu::Action::Attack){
            executeContextAttack();
        }
        else if(action == ContextMenu::Action::Boat){
            executeContextBoat();
        }
        else if(action==ContextMenu::Action::Donate){
            executeContextDonation();
        }
        else if (action == ContextMenu::Action::Alliance){
            executeContextAlliance();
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
                    context_menu.open(index, GetMousePosition(),
                                      GetScreenWidth(), GetScreenHeight());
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
        context_menu.open(index, GetMousePosition(),GetScreenWidth(), GetScreenHeight());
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
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    const TerritoryCell& cell = game.getMap().getCell(column, row);

    entt::entity donador = game.getPlayer();
    entt::entity receiver = cell.owner;

    if (receiver == entt::null || receiver == donador) {
        context_menu.close();
        return;
    }

    //la cantidad donada es la misma destinada al ataque
    const std::size_t donadorTroops = game.troops(donador);
    const std::size_t amount = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);

    //con una tropa no se puede donar para no morir
    if (donadorTroops <= 1 || amount == 0 || amount > donadorTroops) {
        context_menu.close();
        return;
    }

    game.setTroops(donador, game.troops(donador) - amount);
    //no se limita al máximo ni se redondea
    game.setTroops(receiver, game.troops(receiver) + amount);
    context_menu.close();
}

void MainGameState::executeContextAlliance(){
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    const TerritoryCell& cell = game.getMap().getCell(column, row);

    entt::entity player = game.getPlayer();
    entt::entity target = cell.owner;

    if (target == entt::null || target == player) {
        context_menu.close();
        return;
    }

    //un bot tarda aprox 1 seg en responder
    const bool sent = game.getAlliances().sendRequest(
        player,
        target,
        game.getTime(),
        game.getTime() + 1.0f);

    if (sent) {
        showAllianceToast("Solicitud enviada a " + game.info(target).name);
    }

    context_menu.close();
}

//calcula la posicion para los botones de + y -
void MainGameState::updateZoomButtonsLayout(){
    constexpr float size = 56.0f;
    constexpr float gap = 10.0f;
    constexpr float margin = 24.0f;
    constexpr float y = 384.0f;

    const float right =static_cast<float>(GetScreenWidth()) - margin;
    const float x = right - size;

    zoom_plus_rect  = Rectangle{x, y, size, size};
    zoom_minus_rect = Rectangle{x, y + size + gap, size, size};
}

//input de + y -
bool MainGameState::handleZoomButtonsInput(){
    updateZoomButtonsLayout();

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        return false;
    }

    const Vector2 mouse = GetMousePosition();

    if (CheckCollisionPointRec(mouse, zoom_plus_rect)) {
        applyZoomStep(1.0f);
        return true;
    }

    if (CheckCollisionPointRec(mouse, zoom_minus_rect)) {
        applyZoomStep(-1.0f);
        return true;
    }

    return false;
}

void MainGameState::updateAlliancePanelLayout(){
    constexpr float panelW = 330.0f;
    constexpr float panelH = 112.0f;
    constexpr float margin = 24.0f;

    const float x = std::max(8.0f,static_cast<float>(GetScreenWidth()) - panelW - margin);
    const float y = 260.0f;

    alliance_panel_rect = Rectangle{ x, y, panelW, panelH };

    constexpr float buttonW = 138.0f;
    constexpr float buttonH = 28.0f;
    const float buttonY = y + 48.0f;

    alliance_accept_rect =Rectangle{ x + 14.0f, buttonY, buttonW, buttonH };
    alliance_reject_rect =Rectangle{ x + panelW - 14.0f - buttonW, buttonY, buttonW, buttonH };
}

bool MainGameState::handleAlliancePanelInput(){
    entt::entity player = game.getPlayer();
    entt::entity requester = entt::null;
    float expiresAt = 0.0f;

    if (!game.getAlliances().firstPendingTo(player, requester, expiresAt)){
        return false;
    }

    updateAlliancePanelLayout();

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
        return false;
    }

    const Vector2 mouse = GetMousePosition();

    if (CheckCollisionPointRec(mouse, alliance_accept_rect)){
        game.getAlliances().accept(player, requester, game.getTime());
        showAllianceToast("Alianza aceptada con " + game.info(requester).name);
        return true;
    }

    if (CheckCollisionPointRec(mouse, alliance_reject_rect)){
        game.getAlliances().reject(player, requester, game.getTime());
        showAllianceToast("Alianza rechazada con " + game.info(requester).name);
        return true;
    }

    //ell click dentro del panel no afecta a la jugabilidad
    if (CheckCollisionPointRec(mouse, alliance_panel_rect)){
        return true;
    }

    return false;
}

//dibuja los botones
void MainGameState::renderZoomButtons(){
    updateZoomButtonsLayout();

    const Vector2 mouse = GetMousePosition();

    auto drawButton = [&](Rectangle rect, const char* sprite){
        const bool hover = CheckCollisionPointRec(mouse, rect);

        DrawRectangleRounded(
            rect,
            0.20f,
            8,
            hover ? Color{55, 70, 85, 245} : Color{40, 46, 56, 245});

        DrawRectangleRoundedLines(rect, 0.20f, 8, GRAY);

        const float iconSize = rect.width * 0.62f;

        const Rectangle icon{
            rect.x + (rect.width - iconSize) / 2.0f,
            rect.y + (rect.height - iconSize) / 2.0f,
            iconSize,
            iconSize
        };

        UiSprites::drawInRect(sprite, icon, WHITE);
    };

    drawButton(zoom_minus_rect, UiSprites::ZoomOut);
    drawButton(zoom_plus_rect,  UiSprites::ZoomIn);
}

void MainGameState::renderAlliancePanel()
{
    entt::entity player = game.getPlayer();
    entt::entity requester = entt::null;
    float expiresAt = 0.0f;

    if (!game.getAlliances().firstPendingTo(player, requester, expiresAt)){
        return;
    }

    updateAlliancePanelLayout();

    const Vector2 mouse = GetMousePosition();
    const float remaining = std::max(0.0f, expiresAt - game.getTime());
    const float ratio = std::max(0.0f, std::min(1.0f, remaining / 15.0f));
    const std::size_t pending = game.getAlliances().countPendingTo(player);

    //panel
    DrawRectangleRounded(Rectangle{ alliance_panel_rect.x + 2.0f,alliance_panel_rect.y + 2.0f,alliance_panel_rect.width,alliance_panel_rect.height },0.08f, 8, Fade(BLACK, 0.35f));
    DrawRectangleRounded(alliance_panel_rect, 0.08f, 8, Color{30, 34, 42, 245});
    DrawRectangleRoundedLines(alliance_panel_rect, 0.08f, 8, GRAY);

    //texto del panel
    DrawText(game.info(requester).name.c_str(),static_cast<int>(alliance_panel_rect.x + 14.0f),static_cast<int>(alliance_panel_rect.y + 10.0f),18, RAYWHITE);
    DrawText("quiere aliarse contigo",static_cast<int>(alliance_panel_rect.x + 14.0f),static_cast<int>(alliance_panel_rect.y + 30.0f),14, LIGHTGRAY);
    DrawText(TextFormat("%.0f s", remaining),static_cast<int>(alliance_panel_rect.x + alliance_panel_rect.width - 52.0f),static_cast<int>(alliance_panel_rect.y + 30.0f),14, LIGHTGRAY);

    //botones
    const bool hoverAccept =CheckCollisionPointRec(mouse, alliance_accept_rect);
    const bool hoverReject =CheckCollisionPointRec(mouse, alliance_reject_rect);
    DrawRectangleRec(alliance_accept_rect,hoverAccept ? Color{45, 120, 60, 255} : Color{40, 70, 50, 255});
    DrawRectangleLinesEx(alliance_accept_rect, 1.0f, GRAY);
    const char* acceptText = "Aceptar";
    DrawText(acceptText,static_cast<int>(alliance_accept_rect.x+ (alliance_accept_rect.width- MeasureText(acceptText, 16)) / 2.0f),static_cast<int>(alliance_accept_rect.y + 6.0f),16, RAYWHITE);
    DrawRectangleRec(alliance_reject_rect,hoverReject ? Color{150, 55, 55, 255} : Color{80, 42, 42, 255});
    DrawRectangleLinesEx(alliance_reject_rect, 1.0f, GRAY);
    const char* rejectText = "Rechazar";
    DrawText(rejectText,static_cast<int>(alliance_reject_rect.x+ (alliance_reject_rect.width- MeasureText(rejectText, 16)) / 2.0f),static_cast<int>(alliance_reject_rect.y + 6.0f),16, RAYWHITE);

    //tiempo
    const Rectangle bar{
        alliance_panel_rect.x + 14.0f,
        alliance_panel_rect.y + 86.0f,
        alliance_panel_rect.width - 28.0f,
        6.0f
    };

    DrawRectangleRec(bar, Color{20, 24, 30, 255});

    Rectangle fill = bar;
    fill.width *= ratio;
    DrawRectangleRec(fill, Color{220, 180, 60, 255});

    //cola de solicitudes
    if (pending > 1){
        DrawText(TextFormat("Pendientes: %d", static_cast<int>(pending)),static_cast<int>(alliance_panel_rect.x + 14.0f),static_cast<int>(alliance_panel_rect.y + 96.0f),12, GRAY);
    }
}

void MainGameState::showAllianceToast(const std::string& message){
    alliance_toast = message;
    alliance_toast_timer = 3.0f;
}

//para dibujar el mensaje de aviso
void MainGameState::renderAllianceToast()
{
    if (alliance_toast_timer <= 0.0f || alliance_toast.empty()) {
        return;
    }

    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();

    const int fontSize = 18;
    const int textWidth = MeasureText(alliance_toast.c_str(), fontSize);

    const float width = static_cast<float>(textWidth + 28);
    const float height = 34.0f;

    const Rectangle rect{
        (static_cast<float>(screenWidth) - width) / 2.0f,
        static_cast<float>(screenHeight) - 110.0f,
        width,
        height
    };

    const float alpha = std::max(0.0f, std::min(1.0f, alliance_toast_timer));

    DrawRectangleRounded(rect, 0.25f, 8, Fade(BLACK, 0.65f * alpha));
    DrawRectangleRoundedLines(rect, 0.25f, 8, Fade(GRAY, alpha));
    DrawText(alliance_toast.c_str(),static_cast<int>(rect.x + (rect.width - textWidth) / 2.0f),static_cast<int>(rect.y + (rect.height - fontSize) / 2.0f),fontSize,Fade(RAYWHITE, alpha));
}

void MainGameState::executeContextBoat(){
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    if (column < 0 || row < 0
        || column >= width
        || row >= static_cast<int>(game.getMap().getHeight())) {
        context_menu.close();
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

    context_menu.close();
}

void MainGameState::executeContextAttack()
{
    const int index = context_menu.getCellIndex();
    if (index < 0) {
        context_menu.close();
        return;
    }

    const int width = static_cast<int>(game.getMap().getWidth());
    const int column = index % width;
    const int row = index / width;

    if (attack_percent <= 0 || !isCellAttackable(column, row)){
        context_menu.close();
        return;
    }

    const TerritoryCell& cell = game.getMap().getCell(column, row);
    const float ratio = static_cast<float>(attack_percent) / 100.0f;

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

    context_menu.close();
}

void MainGameState::update(float deltaTime)
{
    if (show_quit_confirm || show_pause) return;

    // Los eventos de la partida llegan durante update() a onAllianceEvent/onMatchEnded.
    game.update(deltaTime);
    if (game.isOver()) game_over_timer += deltaTime;

    if (alliance_toast_timer > 0.0f)
    {
        alliance_toast_timer = std::max(0.0f, alliance_toast_timer - deltaTime);
    }
}

// Avisos de alianza que afectan al jugador.
void MainGameState::onAllianceEvent(const AllianceEvent& event)
{
    switch (event.type){
        case AllianceEvent::Type::Accepted:
            showAllianceToast(event.otherName + " ha aceptado la alianza");
            break;
        case AllianceEvent::Type::Rejected:
            showAllianceToast(event.otherName + " ha rechazado la alianza");
            break;
        case AllianceEvent::Type::Broken:
            showAllianceToast("Alianza rota con " + event.otherName);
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
    const Map& map = game.getMap();
    entt::entity player = game.getPlayer();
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

    if (game.getPhase() == GamePhase::PLAYING && !gameOver && winner == entt::null && context_menu.isOpen()){
        const int index = context_menu.getCellIndex();
        const int width = static_cast<int>(map.getWidth());
        const int column = index % width;
        const int row = index / width;

        if (column >= 0 && row >= 0 && column < static_cast<int>(map.getWidth()) && row < static_cast<int>(map.getHeight())){
            const TerritoryCell& cell = map.getCell(column, row);
            entt::entity targetEntity = cell.owner;
            std::string title =(targetEntity == entt::null) ? "Tierra": game.info(targetEntity).name;

            const AllianceManager& alliances = game.getAlliances();
            const bool alreadyAllied =targetEntity != entt::null && alliances.areAllied(player, targetEntity);
            const bool pending =targetEntity != entt::null && alliances.hasPendingFrom(player, targetEntity);
            const float cooldown =targetEntity != entt::null? alliances.cooldownRemaining(player, targetEntity, game.getTime()): 0.0f;

            const bool canAlly =targetEntity != entt::null&& targetEntity != player&& !alreadyAllied&& !pending&& cooldown <= 0.0f;

            std::string allyLabel = "Alianza";
            if (alreadyAllied) {
                allyLabel = "Ya aliados";
            }
            else if (pending) {
                allyLabel = "Solicitud enviada";
            }
            else if (cooldown > 0.0f){
                allyLabel = TextFormat("Espera %d s", static_cast<int>(std::ceil(cooldown)));
            }

            const std::size_t donadorTroops = game.troops(player);
            const std::size_t donation = static_cast<std::size_t>(static_cast<float>(donadorTroops)* attack_percent / 100.0f);
            //con una tropa no se puede donar para no morir
            const bool canDonate =cell.owner != entt::null && cell.owner != player&& donadorTroops > 1 && donation > 0;
            const bool canAttack =(attack_percent > 0) && isCellAttackable(column, row);
            const int attackTroops = static_cast<int>(static_cast<float>(game.troops(player)) * attack_percent / 100.0f);
            const bool canAttackByBoat = context_boat_available;
            context_menu.render(title.c_str(),attack_percent,attackTroops,canAttack,canAttackByBoat,canDonate ? static_cast<int>(donation) : 0,canAlly, allyLabel.c_str());
        }
    }

    renderAlliancePanel();
    if (!gameOver && winner == entt::null) {
        renderZoomButtons();
        renderKeyHints();
    }
    renderAllianceToast();

    hud.drawEndScreen(game, game_over_timer, screenWidth, screenHeight);

    if (show_pause) {
        renderPause();
    }

    if (show_quit_confirm) {
        renderQuitConfirm();
    }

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