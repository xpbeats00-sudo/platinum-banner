<#
.SYNOPSIS
  The keys for Play-Destiny.ps1 -Session tower: Enter at the title, then CONTINUE (triangle, the 1
  key, held) once the post-game screens are filled. Started in the background by Play-Destiny.ps1.
.DESCRIPTION
  It acts only on the game's own log and the companion's log, and only while the game window is in
  front (Drive-D1.ps1 brings it there). It stops pressing as soon as the Tower is launched, and
  gives up after 15 minutes. Everything it does is written to <run folder>\tower-autopilot.log.
#>
param(
    [Parameter(Mandatory)][string]$Name,
    [int]$GiveUpMinutes = 15
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$gameLog = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
$boot = Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot'
$drive = Join-Path $PSScriptRoot 'Drive-D1.ps1'
$deadline = (Get-Date).AddMinutes($GiveUpMinutes)

$run = $null
while (-not $run) {
    if ((Get-Date) -gt $deadline) { exit 2 }
    Start-Sleep -Seconds 2
    $run = Get-ChildItem -LiteralPath $boot -Directory -Filter "*-$Name" -ErrorAction SilentlyContinue | Select-Object -Last 1
}
$log = Join-Path $run.FullName 'tower-autopilot.log'
$hostLog = Join-Path $run.FullName 'activity-host.log'
$watchLog = Join-Path $run.FullName 'guardian-rises-watch.log'
function Note([string]$text) { Add-Content -LiteralPath $log -Value ('{0} {1}' -f (Get-Date).ToString('HH:mm:ss'), $text) -Encoding utf8 }
function Test-LogLine([string]$path, [string]$pattern) { (Test-Path -LiteralPath $path) -and (Select-String -LiteralPath $path -Pattern $pattern -Quiet) }
function Test-GameAlive { [bool](Get-Process -Name shadps4 -ErrorAction SilentlyContinue) }
Note "session $($run.Name)"

# 1. Through the title into the mission.
$started = (Get-Date)
while (-not (Test-LogLine $hostLog 'mission step 0 at')) {
    if ((Get-Date) -gt $deadline) { Note 'the mission did not start; giving up'; exit 3 }
    if ((Get-Date) -gt $started.AddMinutes(1) -and -not (Test-GameAlive)) { Note 'the game is not running; giving up'; exit 3 }
    if (Test-LogLine $gameLog "Entering state 'bootflow:start'") { & $drive -Steps 'key:Return' | Out-Null }
    Start-Sleep -Seconds 4
}
Note 'mission 1 started'

# 2. The companion fills the post-game screens; then CONTINUE.
while (-not (Test-LogLine $watchLog 'post-game screens published')) {
    if ((Get-Date) -gt $deadline -or -not (Test-GameAlive)) { Note 'the post-game screens were not published; giving up'; exit 4 }
    Start-Sleep -Seconds 3
}
Note 'post-game screens published'
foreach ($try in 1..3) {
    Start-Sleep -Seconds $(if ($try -eq 1) { 12 } else { 4 })
    & $drive -Steps 'key:D1:5500' | Out-Null
    Note "CONTINUE held (try $try)"
    $wait = (Get-Date).AddSeconds(45)
    while ((Get-Date) -lt $wait) {
        if (Test-LogLine $hostLog 'world table: activity index 165') { Note 'the Tower was launched'; exit 0 }
        Start-Sleep -Seconds 2
    }
}
Note 'CONTINUE did not launch the Tower; hold the 1 key yourself on the rewards screen'
exit 5
