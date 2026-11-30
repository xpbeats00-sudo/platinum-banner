@echo off
rem Double-click to run Platinum Banner's own native Windows engine (Win32 + Direct3D 12 + XAudio2).
rem It is NOT Destiny: it plays an original placeholder test level (data\levels\test_arena.lvl)
rem with the engine's own movement, weapons, enemies, missions, saves and audio. No emulator, no
rem game files, no servers.
rem   Controls: WASD move, mouse look, Space jump, Shift sprint, Ctrl crouch, left mouse fire,
rem   R reload, E interact, 1-3 weapons, F1 camera, F5/F9 quick save/load, F11 fullscreen,
rem   Esc releases the mouse (Esc again quits). An Xbox controller works too.
rem   Settings and saves: %LOCALAPPDATA%\PlatinumBanner
rem For the original Destiny (PS4 build, emulated) use "Play Destiny.cmd" or "Play A Guardian Rises.cmd".
set "EXE=%~dp0build\RelWithDebInfo\bin\platinum_banner.exe"
if not exist "%EXE%" (
    echo The native build was not found. Build it with:
    echo   powershell -ExecutionPolicy Bypass -File "%~dp0tools\build.ps1" -Config RelWithDebInfo
    pause
    exit /b 1
)
start "" "%EXE%" %*
