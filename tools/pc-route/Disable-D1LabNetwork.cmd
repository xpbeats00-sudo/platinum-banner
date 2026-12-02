@echo off
rem Administrator: undoes Enable-D1LabNetwork.cmd using D1 Reimagined's own script.
rem Removes the 10.77.0.2 address, points the D1 host names back at 127.0.0.1 and restores the
rem emulator's full outbound block. To remove the hosts block entirely, delete the lines between
rem "# >>> D1 local redirects" and "# <<< D1 local redirects" in the hosts file (a backup
rem hosts.d1-backup-* sits next to it).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\..\third_party\d1reimagined-source\tools\ps4_setup\d1-lab-net.ps1" -Mode remove
