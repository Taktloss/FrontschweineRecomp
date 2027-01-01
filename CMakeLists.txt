cmake_minimum_required(VERSION 3.20)
set(PSXRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/psxrecomp" CACHE PATH
    "Path to psxrecomp")
if(NOT EXISTS "${PSXRECOMP_ROOT}/runtime/runtime.cmake")
    message(FATAL_ERROR
        "PSXRecomp runtime is missing: ${PSXRECOMP_ROOT}/runtime/runtime.cmake\n"
        "The psxrecomp framework is vendored at ${PSXRECOMP_ROOT}.\n"
        "Run: git submodule update --init recomp-ui\n"
        "If psxrecomp/ is not in this repository, set -DPSXRECOMP_ROOT=<path-to-psxrecomp>.")
endif()

project(HogsOfWarRecomp LANGUAGES C CXX)

# MSVC only exposes C11 <stdatomic.h> behind an experimental switch; the
# runtime's C sources (e.g. guest_tty.c) need it.
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    add_compile_options($<$<COMPILE_LANGUAGE:C>:/experimental:c11atomics>)
endif()

# --- Opt-in product surfaces (OFF by default in the framework) -------------
# Scaffold prompts / flags fill these. Without recomp-ui, PSX_RECOMP_UI is OFF.
# Setup-host CI requires WIZARD_CMAKE_BLOCK / ENABLE_SETUP_WIZARD (FORCE_SETUP_HOST
# alone does not open first-run / Generate & rebuild).
# Online play: recomp-net's delay sync over UDP, our own room and menu (menu/hm_room, hm_netgame). No lobby server
# and no ICE, so nothing is downloaded and nothing of a third party is asked.
set(PSX_NETPLAY ON CACHE BOOL "Online play" FORCE)
set(RNET_ENABLE_ICE OFF CACHE BOOL "ICE needs a relay server" FORCE)
set(PSX_SETUP_WIZARD ON CACHE BOOL
    "Advertise first-run setup wizard + Generate & rebuild in recomp-ui" FORCE)
include("${PSXRECOMP_ROOT}/runtime/runtime.cmake")

# This project's own mod catalog. The FRAMEWORK stages it -- together with its
# builtin psx.* packages -- into <exe-dir>/mods/bundled, and refuses to
# configure if a catalog exists here but is not declared. Never copy it by
# hand: five titles did, and framework 4cc04be3's rename of the staged
# directory broke all five silently (bead beads-eio.3.101).
set(PSX_PRELOADED_MODS "${CMAKE_CURRENT_SOURCE_DIR}/mods/preloaded")
if(NOT IS_DIRECTORY "${PSX_PRELOADED_MODS}")
    set(PSX_PRELOADED_MODS "NONE")
endif()

psxrecomp_add_game_runtime(psx-runtime
    PRELOADED_MODS_DIR "${PSX_PRELOADED_MODS}"
    # ENABLE_NETPLAY_IF_PRESENT
    # NETPLAY_LOBBY_URL "ws://netplay.retcomm.net:8765"
    ENABLE_SETUP_WIZARD
    WINDOW_TITLE "Frontschweine Recompiled"
    DEFAULT_GAME_CONFIG_PATH "game.toml"
    # Seats of an online game; the game itself keeps its two ports (game.toml players = 2).
    MAX_PLAYERS 4
    APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/psxrecomp.ico"
    # Battle modules the game decompresses at runtime, compiled
    # ahead of time from the player's disc by `generate` (aot/overlays.json).
    GAME_OVERLAY_STATIC_C "${CMAKE_CURRENT_SOURCE_DIR}/generated/overlays_static.c"
    GEN_MARKER "generated/SLES_027.67_dispatch.c"
    # Instant Loading (mods/plugins/instant_loading.c) takes over every data
    # load, so the generic drive-speed accelerators have nothing left to do;
    # host-paced fast loading also stuttered on the game's in-battle reads.
    EXCLUDE_BUILTIN_MODS
        psx.enhancement.cd-speed
        psx.enhancement.fast-loading
    # GEN_FULL_GLOB and CODEGEN_SETUP_SOURCES are lists: a keyword after
    # them is swallowed as another list entry, so they stay last.
    GEN_FULL_GLOB "generated/SLES_027.67_full_*.c"
    CODEGEN_SETUP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/codegen_setup.c"
)

# Game-owned trusted mod plugins (activated by mods/preloaded manifests).
# The PGXP variant clone (PSX_PGXP_VARIANT=ON auto-sibling of psx-runtime)
# builds the same plugin list: without it the catalog's trusted plugins are
# unavailable and the clone refuses to launch with the mods enabled.
set(PSX_GAME_MOD_PLUGIN_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/instant_loading.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/ntsc_60hz.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/busy_waits.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/terrain_line.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/widescreen.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/camera_look.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/intro_skip.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/cheats.c")
target_sources(psx-runtime PRIVATE ${PSX_GAME_MOD_PLUGIN_SOURCES})
if(TARGET psx-runtime-pgxp)
    target_sources(psx-runtime-pgxp PRIVATE ${PSX_GAME_MOD_PLUGIN_SOURCES})
endif()

# Our own menu, before the start and inside the game (menu/). recomp-ui stays as it is: the one call to its user
# interface is renamed for that one file, and so is the picture swap inside the old interface, which tells
# menu/hm_start.cpp when the player leaves an old page.
if(PSX_RECOMP_UI)
    set(_hm_rui "${CMAKE_CURRENT_SOURCE_DIR}/recomp-ui/src/common")
    if(RECOMP_UI_ROOT)
        set(_hm_rui "${RECOMP_UI_ROOT}/src/common")
    endif()
    set(_hm_version "${CMAKE_CURRENT_BINARY_DIR}/menu-version/hm_version.h")
    add_custom_target(hm_version BYPRODUCTS "${_hm_version}"
        COMMAND ${CMAKE_COMMAND} "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}" "-DOUT=${_hm_version}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/menu/version.cmake"
        VERBATIM)
    set(PSX_MENU_SOURCES "")
    foreach(_hm_part core ini binds text pages pads padrun testpads room netgame draw common look game start)
        list(APPEND PSX_MENU_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/menu/hm_${_hm_part}.cpp")
    endforeach()
    foreach(_hm_target psx-runtime psx-runtime-pgxp)
        if(TARGET ${_hm_target})
            target_sources(${_hm_target} PRIVATE ${PSX_MENU_SOURCES})
            target_include_directories(${_hm_target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/menu-version")
            add_dependencies(${_hm_target} hm_version)
        endif()
    endforeach()
    set_property(SOURCE "${_hm_rui}/launcher_ng_capi.c"
        APPEND PROPERTY COMPILE_DEFINITIONS "launcher_backend_run=hm_menu_run")
    set_property(SOURCE "${_hm_rui}/backends/imgui/launcher_imgui.cpp"
        APPEND PROPERTY COMPILE_DEFINITIONS "launcher_platform_present=hm_old_present")
endif()

# Stage runtime configs next to the exe for direct build/ launches. Only copy
# files that exist — never fail POST_BUILD when game_options.toml is absent.
foreach(_PSX_RUNTIME_CONFIG game.toml game_options.toml)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_PSX_RUNTIME_CONFIG}")
        add_custom_command(TARGET psx-runtime POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/${_PSX_RUNTIME_CONFIG}"
                "$<TARGET_FILE_DIR:psx-runtime>/${_PSX_RUNTIME_CONFIG}"
            COMMENT "Staging ${_PSX_RUNTIME_CONFIG}"
            VERBATIM)
    endif()
endforeach()

# Keyboard and mouse defaults beside the exe. A player's own file stays.
if(NOT EXISTS "${CMAKE_BINARY_DIR}/keybinds.ini")
    file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/keybinds.ini" DESTINATION "${CMAKE_BINARY_DIR}")
endif()
