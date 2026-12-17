@echo off
SETLOCAL EnableDelayedExpansion

set CC=zig c++
set BINARY=Overlay.exe
set TARGET=x86_64-windows-gnu

set OUTDIR=x64\%TARGET%
set OUT=%OUTDIR%\%BINARY%

set INCLUDES=-Isrc ^
             -Isrc/external ^
             -Isrc/external/Solis/runtime ^
             -Isrc/external/imgui ^
             -Isrc/external/json/include ^
             -Isrc/external/AsyncLogger/src ^
             -Isrc/external/AsyncLogger/include/AsyncLogger

set DEFINES=-D_CONSOLE -DIMGUI_DEFINE_MATH_OPERATORS -DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS -D_WIN32_WINNT=0x0a00

set LIBS=-ld3d11 -ldxgi -ld3dcompiler_47 -ldwmapi -lgdi32 -luser32 -limm32 -lole32

set SRCS=src/common.cpp ^
         src/config/Config.cpp ^
         src/core/engine/cache/Cache.cpp ^
         src/core/engine/classes/Bomb.cpp ^
         src/core/engine/Engine.cpp ^
         src/core/features/aimbot/Aimbot.cpp ^
         src/core/engine/classes/Game.cpp ^
         src/core/engine/classes/Globals.cpp ^
         src/core/engine/classes/Player.cpp ^
         src/core/engine/classes/Weapon.cpp ^
         src/core/engine/classes/ObserverServices.cpp ^
         src/core/logger/LogHelper.cpp ^
         src/core/memory/Memory.cpp ^
         src/core/offsets/Dumper.cpp ^
         src/core/scripting/hooks/PhysicalInput.cpp ^
         src/core/scripting/Scripting.cpp ^
         src/core/scripting/SolisScript.cpp ^
         src/external/AsyncLogger/src/LogCapture.cpp ^
         src/external/AsyncLogger/src/Logger.cpp ^
         src/external/AsyncLogger/src/LogIntermediate.cpp ^
         src/external/AsyncLogger/src/LogMessage.cpp ^
         src/external/AsyncLogger/src/LogStream.cpp ^
         src/external/imgui/backends/imgui_impl_dx11.cpp ^
         src/external/imgui/backends/imgui_impl_win32.cpp ^
         src/external/imgui/imgui.cpp ^
         src/external/imgui/imgui_demo.cpp ^
         src/external/imgui/imgui_draw.cpp ^
         src/external/imgui/imgui_tables.cpp ^
         src/external/imgui/imgui_widgets.cpp ^
         src/external/timer/timer.cpp ^
         src/gui/frontend/esp/Esp.cpp ^
         src/gui/frontend/menu/Menu.cpp ^
         src/gui/frontend/overlays/Overlays.cpp ^
         src/gui/frontend/theme/Theme.cpp ^
         src/gui/renderer/Renderer.cpp ^
         src/gui/renderer/window/Window.cpp ^
         src/main.cpp

set SOLIS_C=src/external/Solis/runtime/solis.c ^
            src/external/Solis/runtime/solis_std.c ^
            src/external/Solis/compiler/common.c ^
            src/external/Solis/compiler/type.c ^
            src/external/Solis/compiler/std_src.c ^
            src/external/Solis/compiler/lex.c ^
            src/external/Solis/compiler/parse.c ^
            src/external/Solis/compiler/module.c ^
            src/external/Solis/compiler/check.c ^
            src/external/Solis/compiler/gen.c ^
            src/external/Solis/compiler/emit.c

set SOLIS_OBJ=%OUTDIR%\solis
set SOLIS_OBJS=

mkdir "%OUTDIR%" 2>nul
mkdir "%SOLIS_OBJ%" 2>nul

echo compiling solis
for %%f in (%SOLIS_C%) do (
    zig cc -target %TARGET% -std=c23 -O2 -DSOLIS_NO_EMBED -c "%%f" -o "%SOLIS_OBJ%\%%~nf.obj"
    if errorlevel 1 (
        echo build failed.
        pause
        exit /b 1
    )
    set SOLIS_OBJS=!SOLIS_OBJS! "%SOLIS_OBJ%\%%~nf.obj"
)

echo compiling project
%CC% -target %TARGET% -std=c++20 -O3 -Wno-date-time -fno-autolink -include src/common.hpp %DEFINES% %INCLUDES% %SRCS% !SOLIS_OBJS! -o %OUT% %LIBS%

if %ERRORLEVEL% EQU 0 (
    if not exist "%OUTDIR%\scripts" mkdir "%OUTDIR%\scripts"
    copy /Y assets\themes\themes.sl "%OUTDIR%\scripts\" >nul
    echo build successful: %OUT%
) else (
    echo build failed.
)

pause
