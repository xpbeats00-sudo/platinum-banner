<#
.SYNOPSIS
  Reaches the Tower the way the story does, with nobody playing: mission 1 served with upstream's
  quick stand-in schedule (completed a minute after the spawn), the post-game screen, CONTINUE held,
  then the Tower. Reports from the logs whether the game stayed up and which squads went live, and
  saves pictures on arrival and after walking forward.
.DESCRIPTION
  Takes the keyboard and mouse for about six minutes. -AllAreas serves the list that also places
  the plaza's and the hangar's characters (New-TowerNpcList.ps1); without it, upstream's list
  (Tower North only). -KeepOpen leaves the game running in the Tower for play.
#>
param(
    [switch]$AllAreas,
    [switch]$NoVendors,
    # The story's own path (D1 Reimagined maintainer, 2026-12-01; notes/ps4-56578-reveal-tower-2026-11-08.md):
    # CONTINUE launches the reveal (165), served from its own step schedule; after it the client
    # matchmakes the Tower itself as activity 1. world-table-cine-live.txt has rows 0 and 1 for the
    # Tower and 165 for the reveal; the matchmade Tower needs team 0 (D1_AH_TEAM0_ACTIVITIES).
    # Without -Reveal the Tower is served as 165 directly (a stand-in).
    [switch]$Reveal,
    [string]$Name = ('route-' + (Get-Date).ToString('HHmmss')),
    [switch]$KeepOpen
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$pwsh = Join-Path $root '.toolchains\pwsh-7.7.0\pwsh.exe'
$log = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
$drive = Join-Path $PSScriptRoot 'Drive-D1.ps1'
$boot = Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot'
$fx = Join-Path $root 'third_party\d1reimagined-source\ps4\fixtures\56578'
$stage = Join-Path $root 'gamedata\d1r-staging\mission-quick'
$out = Join-Path $root "gamedata\survey\$Name"
New-Item -ItemType Directory -Force $out | Out-Null

# The quick schedule and its lists, staged; the Tower rows name the chosen list.
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
Copy-Item -LiteralPath (Join-Path $fx 'mission') -Destination $stage -Recurse
if ($Reveal) {
    $steps = Join-Path $stage 'lab-agr-quick-then-reveal-steps.txt'
    $table = Join-Path $stage 'world-table-cine-live.txt'
} else {
    $steps = Join-Path $stage 'quick-164.txt'
    Get-Content -LiteralPath (Join-Path $stage 'lab-agr-quick-then-reveal-steps.txt') | Where-Object { $_ -notmatch '^165\s' } | Set-Content -LiteralPath $steps
    $table = Join-Path $stage 'world-table-tower.txt'
}
if ($AllAreas) {
    & (Join-Path $PSScriptRoot 'New-TowerNpcList.ps1') -Fixtures $fx -OutFile (Join-Path $stage 'sensor-clients-city_tower_all-areas.txt') | Write-Host
    $t = [IO.File]::ReadAllText($table)
    [IO.File]::WriteAllText($table, $t.Replace('sensor-clients-city_tower_default1-squads.txt', 'sensor-clients-city_tower_all-areas.txt'))
}
$extra = @("D1_AH_MISSION_STEPS=$steps", "D1_AH_WORLD_TABLE=$table")
if ($Reveal) { $extra += 'D1_AH_TEAM0_ACTIVITIES=410,416,0,1' }
if (-not $NoVendors) {
    $V = Join-Path $fx 'vendor'
    $extra += "D1_ACCOUNT_FILE=$V\account-currencies.bin", "D1_VENDOR_SALES=$V\vendor-sales.tsv", "D1_VENDOR_PROFILE_OBJ=$V\vendor-profile.obj",
        "D1_VENDOR_ITEM_TEMPLATE=$V\vendor-item-template.obj", 'D1_VENDOR_ACCOUNT_SLOTS=308:869:25000,309:873:500,310:4548:200',
        "D1_ORACLE=$(Join-Path $root 'gamedata\d1r-workspace\d1-server\target\release\d1-oracle.exe')"
}
$game = Start-Process $pwsh -WindowStyle Hidden -PassThru -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
    "`"$(Join-Path $PSScriptRoot 'Play-Destiny.ps1')`"", '-Session', 'guardian-rises', '-Name', $Name, '-ServerExtra', "`"$($extra -join ',')`"")
function Get-Run { Get-ChildItem -LiteralPath $boot -Directory -Filter "*-$Name" -ErrorAction SilentlyContinue | Select-Object -Last 1 }
function Wait-HostLine([string]$pattern, [int]$seconds) {
    $deadline = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $deadline) {
        $r = Get-Run
        if ($r -and (Test-Path (Join-Path $r.FullName 'activity-host.log')) -and (Select-String -LiteralPath (Join-Path $r.FullName 'activity-host.log') -Pattern $pattern -Quiet)) { return $true }
        if ($game.HasExited) { return $false }
        Start-Sleep -Seconds 3
    }
    $false
}
$stop = $true
try {
    # Through the title into the mission.
    $deadline = (Get-Date).AddSeconds(420)
    while (-not (Wait-HostLine 'mission step 0 at' 3)) {
        if ((Get-Date) -gt $deadline -or $game.HasExited) { throw 'The mission did not start.' }
        if ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'bootflow:start'" -Quiet)) { & $drive -Steps 'key:Return' | Out-Null }
    }
    'mission started'
    if (-not (Wait-HostLine 'mission step 3 at' 400)) { throw 'The quick schedule did not reach the post-game step.' }
    'post-game step served'
    # The companion (Watch-GuardianRises.ps1) pushes the completed profile, the scoreboard and
    # phase 7 after the completion step; CONTINUE does nothing until the profile says complete.
    $watchLog = Join-Path (Get-Run).FullName 'guardian-rises-watch.log'
    $deadline = (Get-Date).AddSeconds(120)
    while (-not ((Test-Path $watchLog) -and (Select-String -LiteralPath $watchLog -Pattern 'post-game screens published' -Quiet))) {
        if ((Get-Date) -gt $deadline) { throw 'The companion did not publish the post-game screens.' }
        Start-Sleep -Seconds 3
    }
    Get-Content -LiteralPath $watchLog | Select-Object -Last 6
    # The post-game screens, then CONTINUE: triangle (the 1 key) held.
    & $drive -OutDir $out -Steps 'wait:12', 'shot:postgame', 'key:D1:5500', 'wait:6', 'shot:after-hold' | Out-Null
    if (-not (Wait-HostLine 'world table: activity index 165' 60)) {
        & $drive -OutDir $out -Steps 'key:D1:6000', 'wait:6', 'shot:after-hold2' | Out-Null
        if (-not (Wait-HostLine 'world table: activity index 165' 90)) { throw 'CONTINUE did not launch the Tower (see the pictures).' }
    }
    'CONTINUE launched activity 165'
    if ($Reveal) {
        # The reveal plays (its schedule waits for the client's cinematic incidents), then the
        # client launches the Tower itself as activity 1.
        if (-not (Wait-HostLine 'world table: activity index 1 ' 900)) { throw 'The client did not launch the Tower (activity 1) after the reveal.' }
        'the client launched the Tower (activity 1)'
    }
    # Wait for the Tower to finish loading (the client's own state), not a fixed time.
    $loadFrom = @(Select-String -LiteralPath $log -Pattern "Entering state 'activity:in_world'").Count
    $deadline = (Get-Date).AddSeconds(300)
    while (@(Select-String -LiteralPath $log -Pattern "Entering state 'activity:in_world'").Count -le $loadFrom) {
        if ((Get-Date) -gt $deadline -or -not (Get-Process shadps4 -ErrorAction SilentlyContinue)) { break }
        Start-Sleep -Seconds 3
    }
    "Tower loaded: $(@(Select-String -LiteralPath $log -Pattern "Entering state 'activity:in_world'").Count -gt $loadFrom)"
    Start-Sleep -Seconds 20
    & $drive -OutDir $out -Steps 'shot:arrive', 'key:W:5000', 'wait:1', 'shot:walk1', 'key:W:5000', 'wait:1', 'shot:walk2' | Out-Null
    $h = (Get-Content -LiteralPath (Join-Path (Get-Run).FullName 'activity-host.log')) -replace "`e\[[0-9;]*m", ''
    $crash = Select-String -LiteralPath $log -Pattern 'Unhandled Exception' | Select-Object -First 1
    "game running: $([bool](Get-Process shadps4 -ErrorAction SilentlyContinue)); crash: $(if ($crash) { $crash.Line -replace '^.*SignalHandler: ', '' } else { 'none' })"
    "squads live: $(@($h | Select-String 'live members 0 -> 1').Count)"
    $h | Select-String 'live members 0 -> 1' | ForEach-Object { if ($_.Line -match 'squad (0x[0-9a-f]+)/') { $Matches[1] } } | Group-Object | ForEach-Object { "  group $($_.Name): $($_.Count)" }
    $h | Select-String 'world table: activity index|spawn bundle team' | Select-Object -Last 4 | ForEach-Object { '  ' + ($_.Line -replace '^.*?(world table|spawn bundle)', '$1') }
    Select-String -LiteralPath $log -Pattern 'D1: guest fault' | Select-Object -First 1 | ForEach-Object { '  ' + ($_.Line -replace '^.*?D1: ', 'D1: ') }
    "pictures: $out"
    if ($KeepOpen -and (Get-Process shadps4 -ErrorAction SilentlyContinue)) { $stop = $false; 'left open for play' }
} finally {
    if ($stop) {
        $r = Get-Run
        if ($r) { New-Item -ItemType File -Path (Join-Path $r.FullName 'stop') -Force | Out-Null }
        [void]$game.WaitForExit(120000)
    }
}
