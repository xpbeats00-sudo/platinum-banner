<#
.SYNOPSIS
  Checks whether a key pressed while a mouse button is held reaches the game. Starts the orbit
  session, holds the left mouse button over empty space, presses W, S, A and D in turn, releases
  the button, and reports what the runtime logged about the overlay layer taking keys.
.DESCRIPTION
  Takes the keyboard and mouse for about two minutes. -OldBehaviour runs with D1_OVERLAY_KEYS=1
  (the behaviour before patch 0003), to compare.
#>
param([switch]$OldBehaviour, [string]$Name = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$pwsh = Join-Path $root '.toolchains\pwsh-7.7.0\pwsh.exe'
$log = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
$drive = Join-Path $PSScriptRoot 'Drive-D1.ps1'
if (-not $Name) { $Name = 'keys-' + $(if ($OldBehaviour) { 'old-' } else { 'new-' }) + (Get-Date).ToString('HHmmss') }
Add-Type @'
using System; using System.Runtime.InteropServices;
namespace PbKeys { public static class I {
  [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
  public static void Key(byte vk, int ms) { byte sc = (byte)MapVirtualKey(vk, 0); keybd_event(vk, sc, 0, UIntPtr.Zero); System.Threading.Thread.Sleep(ms); keybd_event(vk, sc, 2, UIntPtr.Zero); }
} }
'@
$playArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$(Join-Path $PSScriptRoot 'Play-Destiny.ps1')`"", '-Name', $Name)
if ($OldBehaviour) { $playArgs += '-RuntimeExtra', 'D1_OVERLAY_KEYS=1' }
$game = Start-Process $pwsh -WindowStyle Hidden -PassThru -ArgumentList $playArgs
try {
    $deadline = (Get-Date).AddSeconds(300); Start-Sleep -Seconds 25
    while (-not ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'setup:orbit'" -Quiet))) {
        if ((Get-Date) -gt $deadline -or $game.HasExited) { throw 'Orbit was not reached.' }
        if ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'bootflow:start'" -Quiet)) { & $drive -Steps 'key:Return' | Out-Null }
        Start-Sleep -Seconds 4
    }
    & $drive -Steps 'wait:10', 'key:Return', 'wait:3', 'key:Return', 'wait:3', 'key:Return', 'wait:3', 'key:Escape', 'wait:3', 'key:Escape', 'wait:3', 'move:960,300', 'wait:1' | Out-Null
    $before = @(Select-String -LiteralPath $log -Pattern 'D1 overlay keys').Count
    [PbKeys.I]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)   # left button down
    Start-Sleep -Milliseconds 500
    foreach ($vk in 0x57, 0x53, 0x41, 0x44) { [PbKeys.I]::Key([byte]$vk, 150); Start-Sleep -Milliseconds 250 }
    [PbKeys.I]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)   # left button up
    Start-Sleep -Seconds 2
    # The same four keys with no button held, as the control.
    $mid = @(Select-String -LiteralPath $log -Pattern 'D1 overlay keys').Count
    foreach ($vk in 0x57, 0x53, 0x41, 0x44) { [PbKeys.I]::Key([byte]$vk, 150); Start-Sleep -Milliseconds 250 }
    Start-Sleep -Seconds 2
    $after = @(Select-String -LiteralPath $log -Pattern 'D1 overlay keys')
    "mode: $(if ($OldBehaviour) { 'old behaviour (D1_OVERLAY_KEYS=1)' } else { 'patched' })"
    "keys the overlay layer wanted while the left button was held: $($mid - $before) of 4"
    "keys the overlay layer wanted with no button held:           $($after.Count - $mid) of 4"
    $after | Select-Object -Last 8 | ForEach-Object { ($_.Line -replace '^.*?D1 overlay keys', 'D1 overlay keys') }
} finally {
    $r = Get-ChildItem (Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot') -Directory -Filter "*-$Name" -ErrorAction SilentlyContinue | Select-Object -Last 1
    if ($r) { New-Item -ItemType File -Path (Join-Path $r.FullName 'stop') -Force | Out-Null }
    [void]$game.WaitForExit(120000)
}
