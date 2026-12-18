cmake_minimum_required(VERSION 3.20)

# MSVC localises its /showIncludes lines and Ninja only recognises the English
# ones.  VSLANG only helps when the English resources (the 1033 folder) are
# installed with Visual Studio, so the documented Windows build uses the Visual
# Studio generator, which tracks header dependencies by itself.  Setting it here
# costs nothing and fixes Ninja on a machine that has the English resources.
if(NOT DEFINED ENV{VSLANG})
    set(ENV{VSLANG} 1033)
endif()

project(sc3_portable
        VERSION 0.1.0
        DESCRIPTION "Portable Star Control 3 core: C11 + SDL3 (Win32/headless fallback)"
        LANGUAGES C)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Sc3Options)
include(Sc3Platform)
include(Sc3Warnings)

# ---------------------------------------------------------------------------
# Generated configuration header (version, chosen backend, feature switches)
# ---------------------------------------------------------------------------
configure_file(include/sc3/sc3_config.h.in
               "${CMAKE_CURRENT_BINARY_DIR}/include/sc3/sc3_config.h"
               @ONLY)

set(SC3_INCLUDE_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_BINARY_DIR}/include")

# ---------------------------------------------------------------------------
# sc3_core - everything that is portable and OS independent, plus the backends
#            that this configure was able to enable.
# ---------------------------------------------------------------------------
set(SC3_CORE_SOURCES
    src/core/sc3_fixed.c
    src/core/sc3_surface.c
    src/core/sc3_clock.c
    src/core/sc3_path.c
    src/core/sc3_mixer.c
    src/core/sc3_x86rm.c
    src/core/sc3_selftest.c
    # PORT-ONLY: the launcher's own pieces - the configuration file the exe is
    # installed with, the 8x8 font it can draw before the game's fonts are known,
    # and the screen itself (src/port/).
    src/core/sc3_cfg.c
    src/core/sc3_font8.c
    src/port/sc3_launcher.c
    src/format/sc3_le.c
    src/format/sc3_lzhuff.c
    src/format/sc3_pvl.c
    src/format/sc3_strdat.c
    src/format/sc3_adpcm.c
    src/format/sc3_qvideo.c
    src/game/sc3_data.c
    src/platform/sc3_platform.c)

# Ported game modules live in src/game/ and are picked up automatically, so that
# moving a function in is one file, not an edit of the build too.
file(GLOB SC3_GAME_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.c")
list(APPEND SC3_CORE_SOURCES ${SC3_GAME_SOURCES})

# A PDB for the Release build as well: the crash report (src/game/game_crash.c)
# names functions and source lines with it.  /OPT:REF keeps the exe as small as
# without /DEBUG (which would otherwise switch reference elimination off).
if(MSVC)
    add_compile_options("$<$<CONFIG:Release>:/Zi>")
    add_link_options("$<$<CONFIG:Release>:/DEBUG>" "$<$<CONFIG:Release>:/OPT:REF>")
endif()

add_library(sc3_core STATIC ${SC3_CORE_SOURCES})
target_include_directories(sc3_core PUBLIC ${SC3_INCLUDE_DIRS})
target_include_directories(sc3_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/game")
sc3_apply_flags(sc3_core)

# ---------------------------------------------------------------------------
# Third-party code, vendored unmodified (see LICENSE-NOTICE.md):
#   Nuked-OPL3 - the OPL3 chip the music driver writes to (LGPL-2.1-or-later,
#   its own LICENSE next to it; the rest of the port is MIT).  Built as a
#   library of its own with the compiler's default warnings, not ours.
# ---------------------------------------------------------------------------
add_library(nuked_opl3 STATIC src/third_party/nuked_opl3/opl3.c)
target_include_directories(nuked_opl3 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/third_party/nuked_opl3")
set_property(TARGET nuked_opl3 PROPERTY C_STANDARD 11)
if(MSVC)
    target_compile_options(nuked_opl3 PRIVATE /W1)
elseif(SC3_32BIT)
    target_compile_options(nuked_opl3 PRIVATE -m32)
endif()
target_link_libraries(sc3_core PUBLIC nuked_opl3)

# sin, sqrt, atan2, floor: libm is a library of its own outside the MSVC runtime
if(UNIX)
    target_link_libraries(sc3_core PUBLIC m)
    # the mixer's lock (sc3_mixer.c) is a pthread mutex outside Windows
    find_package(Threads REQUIRED)
    target_link_libraries(sc3_core PUBLIC Threads::Threads)
endif()

# The headless backend always builds: it is what CI and --frames use.
target_sources(sc3_core PRIVATE src/platform/null/sc3_platform_null.c)
target_compile_definitions(sc3_core PUBLIC SC3_BACKEND_NULL=1)

if(SC3_HAVE_WIN32)
    target_sources(sc3_core PRIVATE src/platform/win32/sc3_platform_win32.c)
    target_compile_definitions(sc3_core PUBLIC SC3_BACKEND_WIN32=1)
    target_link_libraries(sc3_core PUBLIC user32 gdi32 winmm dbghelp)
    message(STATUS "sc3: backend win32  ENABLED")
endif()

if(SC3_HAVE_SDL3)
    target_sources(sc3_core PRIVATE src/platform/sdl3/sc3_platform_sdl3.c)
    target_compile_definitions(sc3_core PUBLIC SC3_BACKEND_SDL3=1)
    target_link_libraries(sc3_core PUBLIC ${SC3_SDL3_TARGET})
    message(STATUS "sc3: backend sdl3   ENABLED (${SC3_SDL3_TARGET})")
else()
    message(STATUS "sc3: backend sdl3   DISABLED (set SC3_SDL3_DIR or CMAKE_PREFIX_PATH)")
endif()

# ---------------------------------------------------------------------------
# sc3_portable - the executable
# ---------------------------------------------------------------------------
add_executable(sc3_portable src/main.c)
target_link_libraries(sc3_portable PRIVATE sc3_core)
sc3_apply_flags(sc3_portable)

set_target_properties(sc3_portable PROPERTIES
                      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# A map per executable, for `SC3_CRASH_TRACE`: the trace prints raw frames of a
# Release build (no debugger, no page heap available), and the map is what turns
# them into function + offset.  One shared `/MAP:sc3.map` was useless to the game
# exactly where it was needed: the last target to link overwrote it (the tests
# did), so a crash of `sc3_portable.exe` was resolved through the *test* runner's
# map.  `/OPT:NOICF` keeps the whole-program optimiser from folding two identical
# bodies onto one address, which makes a frame "resolve" to a function it cannot
# be - the trap `STATUS.md` records.
function(sc3_crash_map target)
    if(MSVC)
        target_link_options(${target} PRIVATE
            "/MAP:${CMAKE_BINARY_DIR}/${target}.map" "/MAPINFO:EXPORTS")
        target_link_options(${target} PRIVATE "$<$<CONFIG:Release>:/OPT:NOICF>")
    endif()
endfunction()

sc3_crash_map(sc3_portable)

# An SDL3 shared build needs its DLL next to the executables.
if(SC3_HAVE_SDL3)
    add_custom_command(TARGET sc3_portable POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:${SC3_SDL3_TARGET}>" "$<TARGET_FILE_DIR:sc3_portable>"
        COMMENT "copying the SDL3 runtime next to sc3_portable")
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(SC3_BUILD_TESTS)
    enable_testing()
    add_executable(sc3_tests tests/test_main.c)
    target_link_libraries(sc3_tests PRIVATE sc3_core)
    sc3_apply_flags(sc3_tests)
    set_target_properties(sc3_tests PROPERTIES
                          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    sc3_crash_map(sc3_tests)
    if(SC3_HAVE_SDL3)
        add_custom_command(TARGET sc3_tests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_FILE:${SC3_SDL3_TARGET}>" "$<TARGET_FILE_DIR:sc3_tests>"
            COMMENT "copying the SDL3 runtime next to sc3_tests")
    endif()

    add_test(NAME sc3_selftest COMMAND sc3_tests)
    set_tests_properties(sc3_selftest PROPERTIES SKIP_RETURN_CODE 77)

    # Smoke test of the whole frame loop on the headless backend.  `--demo` is
    # named on purpose: a run with no mode at all is an *installed* start - the
    # game, or the launcher when the game's folders are not known yet (see
    # portable_docs/LAUNCHER.md).
    add_test(NAME sc3_frames COMMAND sc3_portable --demo --backend null --frames 30)
    set_tests_properties(sc3_frames PROPERTIES PASS_REGULAR_EXPRESSION "frames=30")

    # The launcher's headless form: no hand to press Play with, so it reports the
    # decision it would have offered.  A configuration file that points at no game
    # must answer "quit" and name what it was looking for.
    add_test(NAME sc3_launcher COMMAND sc3_portable --launcher --backend null
                         --cfg "${CMAKE_CURRENT_BINARY_DIR}/sc3_test_launcher.cfg")
    set_tests_properties(sc3_launcher PROPERTIES
                         PASS_REGULAR_EXPRESSION "launcher: action=quit reason=")
endif()

message(STATUS "sc3: default backend ${SC3_DEFAULT_BACKEND}")
message(STATUS "sc3: ${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}, ${CMAKE_SIZEOF_VOID_P}-byte pointers")
