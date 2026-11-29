@echo off
rem One-time, administrator: runs D1 Reimagined's own lab-network setup (unmodified).
rem   - names the Microsoft KM-TEST Loopback Adapter "D1 Lab" with 10.77.0.2/24, no gateway
rem   - points D1/Bungie/PSN host names in the hosts file at 10.77.0.2 (backup written first)
rem   - blocks the emulator (build\shadps4\shadPS4.exe) from every address except 10.77.0.0/24
rem If the adapter is missing it opens the Add Hardware wizard and tells you what to pick.
rem Undo with Disable-D1LabNetwork.cmd.
rem Paths come from %APPDATA%\d1reimagined\paths.json.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\..\third_party\d1reimagined-source\tools\ps4_setup\d1-lab-net.ps1" -Mode apply
