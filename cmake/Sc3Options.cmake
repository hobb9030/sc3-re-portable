# Options of the portable build.
#
# The value model of the original sources requires two things from any compiler:
#   * a 32-bit int (guaranteed by C11, checked by a static assertion in sc3_types.h)
#   * an UNSIGNED char (wcc386 semantics) -> -funsigned-char / /J, enforced by CMake
# and one thing from the target: 32-bit pointers, because the data object taken
# from the player's own SC3.EXE holds 32-bit offsets and function pointers.

option(SC3_32BIT "Require a 32-bit target (32-bit pointers in the game data)" ON)
option(SC3_BUILD_TESTS "Build and register the self tests" ON)
option(SC3_WERROR "Treat compiler warnings as errors" OFF)
option(SC3_SDL3 "Enable the SDL3 backend when SDL3 is installed" ON)

set(SC3_DEFAULT_BACKEND "auto" CACHE STRING
    "Backend used when --backend is not given: auto | sdl3 | win32 | null")
set_property(CACHE SC3_DEFAULT_BACKEND PROPERTY STRINGS auto sdl3 win32 null)

# Where to look for SDL3 when it is not in a standard prefix, e.g.
#   -DSC3_SDL3_DIR=C:/deps/SDL3-3.2.0
set(SC3_SDL3_DIR "" CACHE PATH "Directory containing SDL3Config.cmake or cmake/")
