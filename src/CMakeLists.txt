set(CONQUER_SOURCES
    AllianceManager.cpp
    Boat.cpp
    Bot.cpp
    ContextMenu.cpp
    DebugOverlay.cpp
    Entity.cpp
    Game.cpp
    GameState.cpp
    MainGameState.cpp
    Map.cpp
    MapGenerator.cpp
    MenuState.cpp
    Player.cpp
    StateMachine.cpp
    SystemStats.cpp
    WaterPathfinder.cpp
    system/AppSettings.cpp
    system/AudioManager.cpp
    system/Logger.cpp
    system/ResourceManager.cpp
    ui/UiLayout.cpp
    ui/UiSprites.cpp
    ui/UiWidgets.cpp
)


add_library(conquer_core STATIC ${CONQUER_SOURCES})

target_include_directories(conquer_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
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
