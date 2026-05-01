@echo off
::==============================================================================
:: build_win.bat – AutoMute  |  Windows build script
::
:: Usage:
::   build_win.bat                         (VST3 + Standalone only)
::   build_win.bat --aax "C:\AAX_SDK"      (+ AAX)
::   build_win.bat --config Debug          (Debug build, default Release)
::   build_win.bat --clean                 (delete build dir and reconfigure)
::   build_win.bat --aax "C:\AAX_SDK" --config Debug
::
:: Prerequisites:
::   CMake 3.22+  on PATH
::   Visual Studio 2022 with "Desktop development with C++" workload
::   JUCE folder present at .\JUCE\  (see README §6)
::==============================================================================
setlocal EnableDelayedExpansion

:: ── Defaults ──────────────────────────────────────────────────────────────────
set BUILD_CONFIG=Release
set AAX_SDK_PATH=
set BUILD_DIR=build_win
set DO_CLEAN=0

:: ── Parse arguments ───────────────────────────────────────────────────────────
:parse_args
if "%~1"=="" goto end_parse
if /i "%~1"=="--aax"    ( set "AAX_SDK_PATH=%~2" & shift & shift & goto parse_args )
if /i "%~1"=="--config" ( set BUILD_CONFIG=%~2  & shift & shift & goto parse_args )
if /i "%~1"=="--clean"  ( set DO_CLEAN=1        & shift         & goto parse_args )
if /i "%~1"=="--help"   goto show_help
shift
goto parse_args
:end_parse

echo.
echo  +===========================================+
echo  ^|   AutoMute  --  Windows Build Script   ^|
echo  +===========================================+
echo.
echo  Config  : %BUILD_CONFIG%
echo  Build   : %BUILD_DIR%\
if defined AAX_SDK_PATH (
    echo  AAX SDK : %AAX_SDK_PATH%
) else (
    echo  AAX SDK : [not set - VST3 + Standalone only]
)
echo.

:: ── Sanity: CMake on PATH ─────────────────────────────────────────────────────
cmake --version >nul 2>&1
if errorlevel 1 (
    echo [ERROR] CMake not found on PATH.
    echo         Install CMake 3.22+ from https://cmake.org/download/
    exit /b 1
)

:: ── Sanity: JUCE folder present ───────────────────────────────────────────────
if not exist "JUCE\CMakeLists.txt" (
    echo [ERROR] JUCE folder not found at: %CD%\JUCE
    echo.
    echo  Clone it with:
    echo    git clone --depth 1 --branch 7.0.9 https://github.com/juce-framework/JUCE.git
    echo.
    exit /b 1
)

:: ── Optional: AAX SDK check ───────────────────────────────────────────────────
if defined AAX_SDK_PATH (
    if not exist "%AAX_SDK_PATH%\Interfaces\AAX.h" (
        echo [WARNING] AAX SDK not found at: %AAX_SDK_PATH%\Interfaces\AAX.h
        echo           Build the SDK first ^(see cmake/AAXSupport.cmake^).
        echo           Continuing without AAX...
        set AAX_SDK_PATH=
    )
)

:: ── Optional: wipe stale cache ────────────────────────────────────────────────
:: Always clean if the build dir has a CMakeCache.txt pointing at the wrong
:: generator or a missing JUCE path - a stale cache is the #1 cause of
:: "include file not found" errors after project restructuring.
if %DO_CLEAN%==1 (
    if exist "%BUILD_DIR%" (
        echo [clean] Removing %BUILD_DIR%\ ...
        rmdir /s /q "%BUILD_DIR%"
        echo [clean] Done.
        echo.
    )
) else (
    :: Non-destructive check: if there IS a cache but it was built with
    :: FetchContent / wrong JUCE path, warn the user to re-run with --clean
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /i /c:"FetchContent" "%BUILD_DIR%\CMakeCache.txt" >nul 2>&1
        if not errorlevel 1 (
            echo [WARNING] Stale CMake cache detected ^(FetchContent reference found^).
            echo           Re-run with --clean to fix:
            echo             build_win.bat --clean
            echo.
        )
    )
)

:: ── CMake configure ───────────────────────────────────────────────────────────
echo [1/3] Configuring...
echo.

set CMAKE_ARGS=-S . -B %BUILD_DIR% -G "Visual Studio 17 2022" -A x64

if defined AAX_SDK_PATH (
    set CMAKE_ARGS=%CMAKE_ARGS% -DAAX_SDK_PATH="%AAX_SDK_PATH%"
)

cmake %CMAKE_ARGS%
if errorlevel 1 (
    echo.
    echo [ERROR] CMake configure failed. See output above.
    echo.
    echo  Common fixes:
    echo    - Missing JUCE folder: git clone --depth 1 --branch 7.0.9 https://github.com/juce-framework/JUCE.git
    echo    - Stale cache:         build_win.bat --clean
    echo    - Wrong generator:     ensure VS 2022 is installed ^(not just Build Tools^)
    exit /b 1
)

:: ── CMake build ───────────────────────────────────────────────────────────────
echo.
echo [2/3] Building ^(%BUILD_CONFIG%^)...
echo.

cmake --build %BUILD_DIR% --config %BUILD_CONFIG% --parallel
if errorlevel 1 (
    echo.
    echo [ERROR] Build failed. See output above.
    exit /b 1
)

:: ── Output summary ────────────────────────────────────────────────────────────
echo.
echo [3/3] Build complete!
echo.
echo  Output locations:
echo.

set ARTIFACTS=%BUILD_DIR%\AutoMute_artefacts\%BUILD_CONFIG%

if exist "%ARTIFACTS%\VST3\AutoMute.vst3" (
    echo   VST3  :  %ARTIFACTS%\VST3\AutoMute.vst3
) else (
    echo   VST3  :  [not found]
)
if exist "%ARTIFACTS%\Standalone\AutoMute.exe" (
    echo   SA    :  %ARTIFACTS%\Standalone\AutoMute.exe
)
if defined AAX_SDK_PATH (
    if exist "%ARTIFACTS%\AAX\AutoMute.aaxplugin" (
        echo   AAX   :  %ARTIFACTS%\AAX\AutoMute.aaxplugin
    )
)

echo.
echo  Install VST3 by copying AutoMute.vst3 to:
echo    %%COMMONPROGRAMFILES%%\VST3\
echo.
goto :eof

:show_help
echo.
echo  Usage: build_win.bat [options]
echo.
echo  Options:
echo    --aax ^<path^>    Path to AAX SDK 2.8.0 root
echo    --config ^<cfg^>  Release ^(default^) or Debug
echo    --clean          Delete build dir before configuring
echo    --help           Show this message
echo.
exit /b 0
