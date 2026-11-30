<#
.SYNOPSIS
  Starts the Tower session, clicks through the Director (Set Destination > Earth > Restoration >
  Launch), waits, and reports from the logs whether the game stayed up and which squads went live.
  Takes the keyboard and mouse for about four minutes, then stops the session unless -KeepOpen.
#>
param(
    [string[]]$TowerBundles = @('0x80c7a31a', '0x80c7a2ee'),
    [string]$Name = ('tower-' + (Get-Date).ToString('HHmmss')),
    [int]$WatchSeconds = 60,
    [switch]$KeepOpen
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$pwsh = Join-Path $root '.toolchains\pwsh-7.7.0\pwsh.exe'
$log = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
$drive = Join-Path $PSScriptRoot 'Drive-D1.ps1'
$boot = Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot'
$game = Start-Process $pwsh -WindowStyle Hidden -PassThru -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
    "`"$(Join-Path $PSScriptRoot 'Play-Destiny.ps1')`"", '-Session', 'tower', '-Name', $Name, '-TowerBundles', ($TowerBundles -join ','), '-TowerNpcs')
$stop = $true
try {
    $deadline = (Get-Date).AddSeconds(300); Start-Sleep -Seconds 25
    while (-not ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'setup:orbit'" -Quiet))) {
        if ((Get-Date) -gt $deadline -or $game.HasExited) { throw 'Orbit was not reached.' }
        if ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'bootflow:start'" -Quiet)) { & $drive -Steps 'key:Return' | Out-Null }
        Start-Sleep -Seconds 4
    }
    $run = Get-ChildItem -LiteralPath $boot -Directory -Filter "*-$Name" | Select-Object -Last 1
    $hostLog = Join-Path $run.FullName 'activity-host.log'
    $deadline = (Get-Date).AddSeconds(240)
    while (-not (Select-String -LiteralPath $hostLog -Pattern 'activity-host listening' -Quiet)) { if ((Get-Date) -gt $deadline) { throw 'The activity server did not start.' }; Start-Sleep -Seconds 3 }
    & $drive -Steps 'wait:8', 'key:Return', 'wait:3', 'key:Return', 'wait:3', 'key:Return', 'wait:3', 'key:Escape', 'wait:4', 'key:Escape', 'wait:4',
        'move:340,808', 'wait:2', 'click:340,808', 'wait:8', 'click:960,830', 'wait:8', 'click:1034,717', 'wait:5', 'click:1584,820' | Out-Null
    $deadline = (Get-Date).AddSeconds(150)
    while (-not (Select-String -LiteralPath $log -Pattern "Entering state 'activity:in_world'|Unhandled Exception" -Quiet) -and (Get-Date) -lt $deadline -and (Get-Process shadps4 -ErrorAction SilentlyContinue)) { Start-Sleep -Seconds 3 }
    Start-Sleep -Seconds $WatchSeconds
    $h = (Get-Content -LiteralPath $hostLog) -replace "`e\[[0-9;]*m", ''
    $crash = Select-String -LiteralPath $log -Pattern 'Unhandled Exception' | Select-Object -First 1
    "areas added: $($TowerBundles -join ', ')"
    "in the Tower: $(Select-String -LiteralPath $log -Pattern "Entering state 'activity:in_world'" -Quiet); game running: $([bool](Get-Process shadps4 -ErrorAction SilentlyContinue)); crash: $(if ($crash) { $crash.Line -replace '^.*SignalHandler: ', '' } else { 'none' })"
    "squads live: $(@($h | Select-String 'live members 0 -> 1').Count)"
    $h | Select-String 'live members 0 -> 1' | ForEach-Object { if ($_.Line -match 'squad (0x[0-9a-f]+)/') { $Matches[1] } } | Group-Object | ForEach-Object { "  group $($_.Name): $($_.Count)" }
    if ($KeepOpen -and (Get-Process shadps4 -ErrorAction SilentlyContinue)) { $stop = $false; 'left open for play' }
} finally {
    if ($stop) {
        $run = Get-ChildItem -LiteralPath $boot -Directory -Filter "*-$Name" -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($run) { New-Item -ItemType File -Path (Join-Path $run.FullName 'stop') -Force | Out-Null }
        [void]$game.WaitForExit(120000)
    }
}
