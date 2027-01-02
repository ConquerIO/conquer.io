set(CONQUER_SOURCES
    app/GameState.cpp
    app/StateMachine.cpp
    ecs/factories/BoatFactory.cpp
    ecs/factories/GameUiFactory.cpp
    ecs/factories/MenuUiFactory.cpp
    ecs/factories/NationFactory.cpp
    ecs/queries/NationQueries.cpp
    ecs/queries/TerritoryQueries.cpp
    ecs/queries/WaterQueries.cpp
    ecs/resources/AllianceManager.cpp
    ecs/systems/game/AllianceSystem.cpp
    ecs/systems/game/BoatSystem.cpp
    ecs/systems/game/BotAISystem.cpp
    ecs/systems/game/CombatActions.cpp
    ecs/systems/game/DeathSystem.cpp
    ecs/systems/game/ExpansionSystem.cpp
    ecs/systems/game/NavalAssaultSystem.cpp
    ecs/systems/game/Ownership.cpp
    ecs/systems/game/PlayerAttackSystem.cpp
    ecs/systems/game/SpawnSystem.cpp
    ecs/systems/game/TroopGrowthSystem.cpp
    ecs/systems/game/VictorySystem.cpp
    ecs/systems/ui/ToastSystem.cpp
    ecs/systems/ui/UiCommands.cpp
    ecs/systems/ui/UiInputSystem.cpp
    ecs/systems/ui/UiLayoutSystem.cpp
    ecs/systems/ui/UiRenderSystem.cpp
    match/Match.cpp
    render/DebugOverlay.cpp
    render/Hud.cpp
    render/MapRenderer.cpp
    services/AppSettings.cpp
    services/AudioManager.cpp
    services/Localization.cpp
    services/Logger.cpp
    services/ResourceManager.cpp
    services/SystemStats.cpp
    states/MainGameState.cpp
    states/MenuState.cpp
    ui/UiDraw.cpp
    ui/UiLayout.cpp
    ui/UiSprites.cpp
    world/Map.cpp
    world/MapGenerator.cpp
    world/MapTopology.cpp
    world/WaterPathfinder.cpp
)


add_library(conquer_core STATIC ${CONQUER_SOURCES})

# -DCONQUER_VERIFY_COUNTS=ON: compara en cada frame los contadores de celdas
# con un recorrido completo del mapa (lento, solo para pruebas).
option(CONQUER_VERIFY_COUNTS "Verifica los contadores de celdas en cada frame" OFF)
if(CONQUER_VERIFY_COUNTS)
    target_compile_definitions(conquer_core PUBLIC CONQUER_VERIFY_COUNTS)
endif()

target_include_directories(conquer_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

# Cabeceras de terceros (raylib, EnTT, spdlog) como de sistema: sin sus warnings.
target_include_directories(conquer_core SYSTEM PUBLIC
    "${PROJECT_SOURCE_DIR}/vendor/include"
)

target_link_libraries(conquer_core PUBLIC
    imgui
    rlImGui
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_directories(conquer_core PUBLIC
        "${RAYLIB_DIR}"
    )

    target_link_libraries(conquer_core PUBLIC
        raylib
        GL
        m
        pthread
        rt
        X11
    )

elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_link_libraries(conquer_core PUBLIC
        raylib
    )
endif()


add_executable(game main.cpp)
target_link_libraries(game PRIVATE conquer_core)

set_target_properties(conquer_core game PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_compile_definitions(conquer_core PRIVATE
        NOGDI
        NOUSER
        NOSOUND
        NODRAWTEXT
    )

    target_compile_definitions(game PRIVATE
        NOGDI
        NOUSER
        NOSOUND
        NODRAWTEXT
    )

    if(MSVC)
        target_compile_options(conquer_core PRIVATE /utf-8)
        target_compile_options(game PRIVATE /utf-8)
    endif()
endif()
