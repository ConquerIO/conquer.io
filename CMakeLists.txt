cmake_minimum_required(VERSION 3.15)

project(conquer.io
    VERSION 1.0.0
    DESCRIPTION "Conquer.io RTS"
    LANGUAGES CXX
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(RAYLIB_DIR "${PROJECT_SOURCE_DIR}/vendor/lib")
endif()

add_subdirectory(vendor)
add_subdirectory(src)


set_target_properties(game PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}"
)