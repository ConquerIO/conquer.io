cmake_minimum_required(VERSION 3.22)

project(conquer.io
    VERSION 1.1.0
    DESCRIPTION "Conquer.io RTS"
    LANGUAGES C CXX
)

include(CTest)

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

find_package(Intl REQUIRED)
target_link_libraries(conquer_core PUBLIC Intl::Intl)

find_program(MSGFMT_EXECUTABLE msgfmt REQUIRED)

file(GLOB PO_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/po/*.po")
set(MO_FILES)
foreach(PO_FILE ${PO_FILES})
    get_filename_component(LANG_CODE "${PO_FILE}" NAME_WE)
    set(MO_DIR "${CMAKE_SOURCE_DIR}/assets/lang/${LANG_CODE}/LC_MESSAGES")
    set(MO_FILE "${MO_DIR}/conquer.io.mo")
    add_custom_command(
        OUTPUT "${MO_FILE}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${MO_DIR}"
        COMMAND "${MSGFMT_EXECUTABLE}" --check -o "${MO_FILE}" "${PO_FILE}"
        DEPENDS "${PO_FILE}"
        COMMENT "Generando catálogo ${LANG_CODE}.mo"
        VERBATIM
    )
    list(APPEND MO_FILES "${MO_FILE}")
endforeach()
add_custom_target(translations ALL DEPENDS ${MO_FILES})
add_dependencies(game translations)

set_target_properties(game PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${PROJECT_SOURCE_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${PROJECT_SOURCE_DIR}"
)


if(WIN32 AND MSVC)
    include(InstallRequiredSystemLibraries)
endif()

if(WIN32)
    install(TARGETS game
        RUNTIME DESTINATION .
    )

    install(DIRECTORY assets maps
        DESTINATION .
    )

    if(Intl_LIBRARY_RELEASE)
        set(_intl_library "${Intl_LIBRARY_RELEASE}")
    else()
        set(_intl_library "${Intl_LIBRARY}")
    endif()
    if(_intl_library)
        get_filename_component(_intl_lib_dir "${_intl_library}" DIRECTORY)
        get_filename_component(_intl_root_dir "${_intl_lib_dir}" DIRECTORY)
        file(GLOB _intl_runtime_dlls
            "${_intl_root_dir}/bin/*intl*.dll"
            "${_intl_root_dir}/bin/*iconv*.dll"
        )
        if(_intl_runtime_dlls)
            install(FILES ${_intl_runtime_dlls} DESTINATION .)
        endif()
    endif()

    install(FILES LICENSE README.md
        DESTINATION .
    )

    if(MSVC AND CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
        install(FILES ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}
            DESTINATION .
        )
    endif()
else()
    install(PROGRAMS "$<TARGET_FILE:game>"
        DESTINATION games
        RENAME conquer.io
    )

    install(DIRECTORY assets maps
        DESTINATION share/conquer.io
    )

    install(FILES LICENSE README.md
        DESTINATION share/doc/conquer.io
    )
endif()

set(CPACK_PACKAGE_NAME "conquer.io")
set(CPACK_PACKAGE_VENDOR "WarGames")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Conquer.io RTS")
set(CPACK_PACKAGE_CONTACT "israelizqdo <israelizqdo@users.noreply.github.com>")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/dist")

if(WIN32)
    find_program(MAKENSIS_EXECUTABLE makensis)

    if(MAKENSIS_EXECUTABLE)
        set(CPACK_GENERATOR "NSIS;ZIP")
    else()
        set(CPACK_GENERATOR "ZIP")
    endif()

    set(CPACK_PACKAGE_FILE_NAME "conquer.io-${PROJECT_VERSION}-win64")
    set(CPACK_NSIS_PACKAGE_NAME "Conquer.io")
    set(CPACK_NSIS_DISPLAY_NAME "Conquer.io")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "Conquer.io")
    set(CPACK_PACKAGE_EXECUTABLES "game;Conquer.io")

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CPACK_GENERATOR "DEB")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "israelizqdo <israelizqdo@users.noreply.github.com>")
    set(CPACK_DEBIAN_PACKAGE_SECTION "games")
    set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
    set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/ConquerIO/conquer.io")
    set(CPACK_DEBIAN_PACKAGE_VERSION "${PROJECT_VERSION}-1")
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6, libgcc-s1, libstdc++6, libx11-6, libgl1, libasound2 | libasound2t64")
endif()

include(CPack)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
