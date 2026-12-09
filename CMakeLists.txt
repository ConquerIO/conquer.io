cmake_minimum_required(VERSION 3.22)

project(conquer.io
    VERSION 1.0.1
    DESCRIPTION "Conquer.io RTS"
    LANGUAGES C CXX
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(RAYLIB_DIR "${PROJECT_SOURCE_DIR}/vendor/lib")

elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    include(FetchContent)

    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 1829f9282c1ad392a529899b9572e85378de04fc
    )
    FetchContent_MakeAvailable(raylib)
endif()

add_subdirectory(vendor)
add_subdirectory(src)

set_target_properties(game PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${PROJECT_SOURCE_DIR}"
)
