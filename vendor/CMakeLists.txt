add_library(imgui STATIC
    imgui/imgui.cpp
    imgui/imgui_draw.cpp
    imgui/imgui_tables.cpp
    imgui/imgui_widgets.cpp
)

target_include_directories(imgui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui"
)

add_library(rlImGui STATIC
    rlImGui/rlImGui.cpp
)

target_include_directories(rlImGui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/rlImGui"
    "${PROJECT_SOURCE_DIR}/vendor/include"
)

target_link_libraries(rlImGui PUBLIC imgui)

target_compile_definitions(rlImGui PUBLIC NO_FONT_AWESOME)

set_target_properties(imgui rlImGui PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)