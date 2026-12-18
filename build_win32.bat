@echo off
rem ---------------------------------------------------------------------------
rem Windows x86 build of the portable Star Control 3 core.
rem
rem   build_win32.bat            Debug
rem   build_win32.bat Release    Release
rem   build_win32.bat test       Release + ctest + the start-up save oracle
rem
rem The Visual Studio generator is used on purpose: it tracks header
rem dependencies itself, while Ninja depends on MSVC's /showIncludes output,
rem which is localised on a non-English Visual Studio (this machine ships only
rem the Russian resources, so Ninja silently stops rebuilding files when a
rem header changes).  CMake picks the newest installed Visual Studio; -A Win32
rem selects the 32-bit target the game data requires.
rem
rem An SDL3 development package (the official "SDL3-devel-*-VC.zip", unpacked)
rem is picked up automatically when it sits next to the repository
rem (../SDL3-3.4.20) or in third_party/SDL3; otherwise the Win32 backend is used.
rem ---------------------------------------------------------------------------
setlocal
set "ROOT=%~dp0"
set "CFG=%~1"
if "%CFG%"=="" set "CFG=Debug"
set "DO_TEST="
if /I "%CFG%"=="test" (
    set "CFG=Release"
    set "DO_TEST=1"
)

rem --- find an SDL3 development package -------------------------------------
set "SDL3_DIR="
for %%D in ("%ROOT%third_party\SDL3") do (
    if not defined SDL3_DIR if exist "%%~fD\cmake\SDL3Config.cmake" set "SDL3_DIR=%%~fD"
)
if not defined SDL3_DIR (
    for /d %%D in ("%ROOT%..\SDL3-*") do (
        if not defined SDL3_DIR if exist "%%~fD\cmake\SDL3Config.cmake" set "SDL3_DIR=%%~fD"
    )
)
if defined SDL3_DIR (
    echo [sc3] SDL3 development package: %SDL3_DIR%
) else (
    echo [sc3] SDL3 not found - building with the Win32 backend only
)

echo [sc3] configure (%CFG%)
if defined SDL3_DIR (
    cmake -S "%ROOT%." -B "%ROOT%build\win32" -A Win32 ^
          -DSC3_32BIT=ON -DSC3_BUILD_TESTS=ON -DSC3_SDL3_DIR="%SDL3_DIR%"
) else (
    cmake -S "%ROOT%." -B "%ROOT%build\win32" -A Win32 ^
          -DSC3_32BIT=ON -DSC3_BUILD_TESTS=ON
)
if errorlevel 1 goto :fail

echo [sc3] build
cmake --build "%ROOT%build\win32" --config %CFG%
if errorlevel 1 goto :fail

echo.
echo [sc3] built:
dir /b "%ROOT%build\win32\bin\%CFG%\*.exe"

if defined DO_TEST (
    echo.
    echo [sc3] ctest
    ctest --test-dir "%ROOT%build\win32" -C %CFG% --output-on-failure
    if errorlevel 1 goto :fail

    rem The S2 channel of portable_docs/ORACLE.md: the start-up save against the
    rem game's own RESTART.DAT, byte for byte.  Skipped when the game data is not
    rem next to the repository.
    echo.
    echo [sc3] save oracle
    py -3 "%ROOT%tools\oracle\save_oracle.py"
    if errorlevel 1 goto :fail
)
exit /b 0

:fail
echo [sc3] FAILED
exit /b 1
