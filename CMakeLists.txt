cmake_minimum_required(VERSION 3.20)
set(PSXRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/psxrecomp" CACHE PATH
    "Path to psxrecomp")
if(NOT EXISTS "${PSXRECOMP_ROOT}/runtime/runtime.cmake")
    message(FATAL_ERROR
        "PSXRecomp runtime is missing: ${PSXRECOMP_ROOT}/runtime/runtime.cmake\n"
        "This project expects the psxrecomp framework checkout at ${PSXRECOMP_ROOT}.\n"
        "Run: git submodule update --init --recursive\n"
        "If psxrecomp/ is not a submodule, set -DPSXRECOMP_ROOT=<path-to-psxrecomp>.")
endif()

project(WE2002Recompiled LANGUAGES C CXX)

# --- Opt-in product surfaces (OFF by default in the framework) -------------
# Scaffold prompts / flags fill these. Without recomp-ui, PSX_RECOMP_UI is OFF.
# The wizard (WIZARD_CMAKE_BLOCK / ENABLE_SETUP_WIZARD) is the first-run disc
# picker; releases are compiled from the committed generated/ C, so it never
# needs to generate or rebuild anything on a player's machine.
# recomp-ui submodule present (PSX_RECOMP_UI defaults ON).
# Full netplay UI -- enable after adding recomp-ui + testing:
# if(EXISTS "${PSXRECOMP_ROOT}/lib/recomp-net/CMakeLists.txt")
#     set(PSX_NETPLAY ON CACHE BOOL "..." FORCE)
# endif()
set(PSX_SETUP_WIZARD ON CACHE BOOL
    "Advertise first-run setup wizard + Generate & rebuild in recomp-ui" FORCE)
include("${PSXRECOMP_ROOT}/runtime/runtime.cmake")

# This project's own mod catalog. The FRAMEWORK stages it -- together with its
# builtin psx.* packages -- into <exe-dir>/mods/bundled, and refuses to
# configure if a catalog exists here but is not declared. Shared Internal
# Resolution is included even with a builtin allowlist, enabled at 4x on fresh
# profiles, with 1x..32x choices; do not supply a title-local copy of that id.
# Never copy the catalog by hand: five titles did, and framework 4cc04be3's rename of the staged
# directory broke all five silently (bead beads-eio.3.101).
set(PSX_PRELOADED_MODS "${CMAKE_CURRENT_SOURCE_DIR}/mods/preloaded")
if(NOT IS_DIRECTORY "${PSX_PRELOADED_MODS}")
    set(PSX_PRELOADED_MODS "NONE")
endif()

psxrecomp_add_game_runtime(psx-runtime
    PRELOADED_MODS_DIR "${PSX_PRELOADED_MODS}"
    # ENABLE_NETPLAY_IF_PRESENT
    # NETPLAY_LOBBY_URL ws://netplay.retcomm.net:8765
    ENABLE_SETUP_WIZARD
    WINDOW_TITLE "WE2002Recompiled"
    DEFAULT_GAME_CONFIG_PATH "game.toml"
    MAX_PLAYERS 2
    # LAUNCHER_BOXART "${CMAKE_CURRENT_SOURCE_DIR}/launcher_assets/img/boxart.tga"
    APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/psxrecomp.ico"
    # Committed game C (psxrecomp_cli.py generate; git add generated). Release
    # CI configures with -DPSXRECOMP_REQUIRE_GAME_C=ON so a checkout without
    # it fails instead of building a setup host.
    GEN_MARKER "generated/SLPM_870.56_dispatch.c"
    GEN_FULL_GLOB "generated/SLPM_870.56_full_*.c"
    CODEGEN_SETUP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/codegen_setup.c"
    EXTRAS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tools/brasileirao/plugin/bancos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/brasileirao/plugin/escolha.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/brasileirao/plugin/larga.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/traducao/plugin/ptbr.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/nucleo.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/remendos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/imagens.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/blocos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/rostos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/gameplay.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/dribles.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/cameras.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/tela.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/menus.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/audio.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/carreira_mundo.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/carreira_regras.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/carreira.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/estadios.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/movimento.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/clubes.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/atributos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/efeitos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/frente.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/comandos.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/taticas.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/nativo.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/faixa.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/estatisticas.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/historico.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/comissao.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/assistente.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/motor_plano.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/motor_decide.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/motor_jogo.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/fds/plugin/motor_ia.c"
)

# MSVC: enable C11 atomics for the runtime sources that include <stdatomic.h>
# (the framework only does this for audio_trace.c) and supply the GCC atomic
# builtins used by the GL renderer. No framework file is modified.
if(MSVC)
    foreach(_src debug_server gpu_gl_renderer guest_tty host_overlay host_span_ring
                 latency_ring render_thread starvation_ring)
        set_property(SOURCE "${PSXRECOMP_ROOT}/runtime/src/${_src}.c"
            APPEND PROPERTY COMPILE_OPTIONS /experimental:c11atomics)
    endforeach()
    set_property(SOURCE "${PSXRECOMP_ROOT}/runtime/src/gpu_gl_renderer.c"
        APPEND PROPERTY COMPILE_OPTIONS "/FI${CMAKE_CURRENT_SOURCE_DIR}/tools/compat/msvc_atomics.h")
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
