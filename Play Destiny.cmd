@echo off
rem Double-click to play: starts the local stand-in servers and Destiny with PC settings.
rem Settings: gamedata\destiny-pc.json   Details: docs\PC_ROUTE.md
"%~dp0.toolchains\pwsh-7.7.0\pwsh.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\pc-route\Play-Destiny.ps1"
if errorlevel 1 pause
