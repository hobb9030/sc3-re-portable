# Detects the target and the backends that can be compiled.

set(SC3_HAVE_WIN32 OFF)
set(SC3_HAVE_SDL3 OFF)
set(SC3_SDL3_TARGET "")

# --- target width -----------------------------------------------------------
if(SC3_32BIT AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "This project targets 32-bit by design: the data object of the player's "
        "SC3.EXE contains 32-bit offsets and 1461 function pointers, so 64-bit "
        "pointers change the layout of the game's data.\n"
        "  Visual Studio generator : configure with -A Win32\n"
        "  Ninja / Makefiles       : run vcvarsall.bat x86 first (Windows) or use -m32 (GCC/Clang)\n"
        "  Experimenting only      : pass -DSC3_32BIT=OFF (the game data layer will be wrong)")
endif()

# --- Windows backend (no external dependency) -------------------------------
if(WIN32)
    set(SC3_HAVE_WIN32 ON)
endif()

# --- SDL3 backend -----------------------------------------------------------
if(SC3_SDL3)
    # Convention: an unpacked SDL3 development package dropped into
    # src_portable/third_party/SDL3/ is found without any option.  The official
    # "SDL3-devel-*-VC.zip" has this layout:
    #   third_party/SDL3/include/SDL3/*.h
    #   third_party/SDL3/lib/x86/SDL3.lib
    #   third_party/SDL3/cmake/SDL3Config.cmake
    set(SC3_SDL3_BUNDLED "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL3")
    if(EXISTS "${SC3_SDL3_BUNDLED}")
        list(APPEND CMAKE_PREFIX_PATH "${SC3_SDL3_BUNDLED}")
        if(EXISTS "${SC3_SDL3_BUNDLED}/cmake")
            list(APPEND CMAKE_PREFIX_PATH "${SC3_SDL3_BUNDLED}/cmake")
        endif()
        message(STATUS "sc3: SDL3 found in third_party/SDL3")
    endif()

    if(SC3_SDL3_DIR)
        list(APPEND CMAKE_PREFIX_PATH "${SC3_SDL3_DIR}")
    endif()

    find_package(SDL3 QUIET CONFIG)
    if(NOT SDL3_FOUND)
        find_package(sdl3 QUIET CONFIG)   # some package managers use the lower case name
    endif()

    if(TARGET SDL3::SDL3)
        set(SC3_HAVE_SDL3 ON)
        set(SC3_SDL3_TARGET SDL3::SDL3)
    elseif(TARGET SDL3::SDL3-static)
        set(SC3_HAVE_SDL3 ON)
        set(SC3_SDL3_TARGET SDL3::SDL3-static)
    elseif(TARGET SDL3::SDL3-shared)
        set(SC3_HAVE_SDL3 ON)
        set(SC3_SDL3_TARGET SDL3::SDL3-shared)
    endif()
endif()

# --- default backend --------------------------------------------------------
if(SC3_DEFAULT_BACKEND STREQUAL "auto")
    if(SC3_HAVE_SDL3)
        set(SC3_DEFAULT_BACKEND "sdl3")
    elseif(SC3_HAVE_WIN32)
        set(SC3_DEFAULT_BACKEND "win32")
    else()
        set(SC3_DEFAULT_BACKEND "null")
    endif()
endif()

if(SC3_DEFAULT_BACKEND STREQUAL "sdl3" AND NOT SC3_HAVE_SDL3)
    message(FATAL_ERROR "SC3_DEFAULT_BACKEND=sdl3 but SDL3 was not found")
endif()
if(SC3_DEFAULT_BACKEND STREQUAL "win32" AND NOT SC3_HAVE_WIN32)
    message(FATAL_ERROR "SC3_DEFAULT_BACKEND=win32 but this is not a Windows target")
endif()
