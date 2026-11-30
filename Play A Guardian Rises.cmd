@echo off
rem Double-click to play mission 1 as a new Guardian: A Guardian Rises, driven by D1 Reimagined's
rem step schedule (objectives, the rifle, the Breach's Fallen, the Divide, Dock 13, the outro).
rem Wait at the title screen about ten seconds before pressing Enter, so the servers are ready.
rem Settings: gamedata\destiny-pc.json   Details: docs\D1R_ROADMAP_STATUS.md
"%~dp0.toolchains\pwsh-7.7.0\pwsh.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\pc-route\Play-Destiny.ps1" -Session guardian-rises
if errorlevel 1 pause
