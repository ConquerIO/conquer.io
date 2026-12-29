#pragma once
#include "ui/UiTheme.hpp"
#include <raylib.h>
#include <entt/entt.hpp>

// Interfaz de la partida construida como entidades del registry de UI.
namespace game_ui {

// Grupos de widgets que se muestran y ocultan juntos.
enum Screen : int {
    Pause = 1,
    QuitConfirm,
    ZoomButtons,
    AlliancePanel,
    ContextMenu,
    Toast,
};

// Acciones que emiten los widgets al pulsarse.
enum Action : int {
    PauseResume = 1,
    PauseExit,
    QuitConfirmYes,
    QuitCancel,
    ZoomIn,
    ZoomOut,
    AllianceAccept,
    AllianceReject,
    MenuAttack,
    MenuBoat,
    MenuObjective,
    MenuDonate,
    MenuAlliance,
};

// Widgets cuyo contenido cambia durante la partida.
struct Handles {
    entt::entity pauseResume = entt::null;
    entt::entity quitNo = entt::null;

    entt::entity allianceName = entt::null;
    entt::entity allianceTime = entt::null;
    entt::entity allianceProgress = entt::null;
    entt::entity alliancePending = entt::null;

    entt::entity toast = entt::null;

    entt::entity menuPanel = entt::null;
    entt::entity menuTitle = entt::null;
    entt::entity menuAttack = entt::null;
    entt::entity menuBoat = entt::null;
    entt::entity menuObjective = entt::null;
    entt::entity menuDonate = entt::null;
    entt::entity menuAlliance = entt::null;
};

Handles create(entt::registry& registry, const UiTheme& theme);

// Coloca el menú contextual junto al ratón sin salirse de la pantalla.
void placeContextMenu(entt::registry& registry, const Handles& handles, Vector2 mouse,
                      int screenWidth, int screenHeight);

} // namespace game_ui
