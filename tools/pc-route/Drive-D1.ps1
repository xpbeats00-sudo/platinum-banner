<#
.SYNOPSIS
  Drives the running game window for surveys: clicks at picture positions, key presses, waits and
  screenshots, in order.
.DESCRIPTION
  Positions are in the game picture's own 1920 x 1080 space and are scaled to the window's client
  area, so they hold at any window size. With the Platinum Banner cursor patch the game's cursor
  sits where the pointer is, so a click lands on what is at that position.

  Steps (strings, run in order):
    click:X,Y          move the pointer there and press the left button (cross in menus)
    rclick:X,Y         right button (circle in menus)
    move:X,Y           move only
    key:NAME[:MS]      press a key (System.Windows.Forms.Keys name), held MS (default 120)
    wait:SECONDS
    shot:NAME          save OutDir\NAME.png (half size)
  It takes the keyboard focus and moves the real mouse pointer.
.EXAMPLE
  .\Drive-D1.ps1 -OutDir gamedata\survey\x -Steps 'key:Return','wait:3','click:350,805','wait:6','shot:director'
#>
param(
    [Parameter(Mandatory)][string[]]$Steps,
    [string]$OutDir = ''
)
$ErrorActionPreference = 'Stop'
$Steps = @($Steps | ForEach-Object { $_ -split ';' } | Where-Object { $_ })
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
namespace PbDrive { public static class W {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
} }
'@
[void][PbDrive.W]::SetProcessDPIAware()
$emu = Get-Process shadps4 -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne [IntPtr]::Zero } | Select-Object -First 1
if (-not $emu) { throw 'No game window' }
$h = $emu.MainWindowHandle

function Focus {
    if ([PbDrive.W]::GetForegroundWindow() -eq $h) { return }
    [PbDrive.W]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero); [PbDrive.W]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
    [void][PbDrive.W]::ShowWindow($h, 9); [void][PbDrive.W]::SetForegroundWindow($h)
    Start-Sleep -Milliseconds 300
}
function Get-Client {
    $rc = New-Object PbDrive.W+RECT; [void][PbDrive.W]::GetClientRect($h, [ref]$rc)
    $o = New-Object PbDrive.W+POINT; [void][PbDrive.W]::ClientToScreen($h, [ref]$o)
    [pscustomobject]@{ X = $o.X; Y = $o.Y; W = $rc.R; H = $rc.B }
}
function Move-To([double]$x, [double]$y) {
    $c = Get-Client
    # The picture keeps 16:9 inside the client area.
    $pw = $c.W; $ph = $c.W * 9 / 16
    if ($ph -gt $c.H) { $ph = $c.H; $pw = $c.H * 16 / 9 }
    $sx = [int]($c.X + ($c.W - $pw) / 2 + $x / 1920 * $pw)
    $sy = [int]($c.Y + ($c.H - $ph) / 2 + $y / 1080 * $ph)
    [void][PbDrive.W]::SetCursorPos($sx + 4, $sy + 4); Start-Sleep -Milliseconds 120
    [void][PbDrive.W]::SetCursorPos($sx, $sy); Start-Sleep -Milliseconds 450
}
function Press-Mouse([uint32]$down, [uint32]$up) {
    [PbDrive.W]::mouse_event($down, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 140
    [PbDrive.W]::mouse_event($up, 0, 0, 0, [UIntPtr]::Zero)
}
function Save-Shot([string]$name) {
    if (-not $OutDir) { throw 'shot: needs -OutDir' }
    # The capture copies the screen where the game window sits. If another window is in front it
    # would record that window instead (someone's chat, for instance), so skip the frame.
    if ([PbDrive.W]::GetForegroundWindow() -ne $h) {
        Write-Host "shot ${name}: skipped, the game window is not in front"
        return
    }
    New-Item -ItemType Directory -Force $OutDir | Out-Null
    $c = Get-Client
    $bmp = New-Object System.Drawing.Bitmap $c.W, $c.H
    $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($c.X, $c.Y, 0, 0, $bmp.Size); $g.Dispose()
    $small = New-Object System.Drawing.Bitmap $bmp, ([int]($c.W / 2)), ([int]($c.H / 2))
    $small.Save((Join-Path $OutDir "$name.png")); $bmp.Dispose(); $small.Dispose()
}

foreach ($s in $Steps) {
    $p = $s -split ':'
    switch ($p[0]) {
        'wait' { Start-Sleep -Milliseconds ([int]([double]$p[1] * 1000)) }
        'shot' { Save-Shot $p[1] }
        'move' { Focus; $xy = $p[1] -split ','; Move-To $xy[0] $xy[1] }
        'click' { Focus; $xy = $p[1] -split ','; Move-To $xy[0] $xy[1]; Press-Mouse 0x2 0x4 }
        'rclick' { Focus; $xy = $p[1] -split ','; Move-To $xy[0] $xy[1]; Press-Mouse 0x8 0x10 }
        'key' {
            Focus
            $vk = [byte][uint32][Windows.Forms.Keys]::($p[1])
            $scan = [byte][PbDrive.W]::MapVirtualKey($vk, 0)
            $ext = [uint32]$(if ($vk -ge 0x25 -and $vk -le 0x28) { 1 } else { 0 })
            [PbDrive.W]::keybd_event($vk, $scan, $ext, [UIntPtr]::Zero)
            Start-Sleep -Milliseconds $(if ($p.Count -gt 2) { [int]$p[2] } else { 120 })
            [PbDrive.W]::keybd_event($vk, $scan, ($ext -bor 2), [UIntPtr]::Zero)
        }
        default { throw "Unknown step: $s" }
    }
    Start-Sleep -Milliseconds 150
}
