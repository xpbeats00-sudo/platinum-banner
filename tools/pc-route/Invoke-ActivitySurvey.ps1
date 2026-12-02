<#
.SYNOPSIS
  Activity survey, stage 2 (in game): for each activity index, boots the game, launches it and
  records what the client did.
.DESCRIPTION
  One full session per activity:
    1. Play-Destiny.ps1 with the generated world for that activity only (D1_AH_WORLDS,
       D1_AH_WORLDS_ACTIVITIES=<index>) and D1_AH_ACTIVITY_REMAP=<menu activity>:<index>, so the
       stand-in serves <index> when the client launches the menu activity.
    2. Waits for orbit, dismisses the news pop-ups and clicks Set Destination > Earth > the
       Restoration node > LAUNCH (positions measured at 1920 x 1080; Drive-D1.ps1 scales them).
    3. Watches the game's own state log for -WatchSeconds, saving frames, then stops the session.
  Output: gamedata\survey\<index>\ (frames, states.txt, host.txt) and gamedata\survey\results.csv.

  This takes the keyboard focus and the mouse for the whole run. It records what happened; it
  does not judge whether an activity plays as the original did.
.EXAMPLE
  powershell -File tools\pc-route\Invoke-ActivitySurvey.ps1 -Activities 166,164
#>
param(
    # Activity indexes. A string so that "164,168" survives `powershell -File` (which would
    # otherwise hand an [int[]] parameter the single number 164168).
    [Parameter(Mandatory)][string[]]$Activities,
    [int]$MenuActivity = 166,   # what the Director's Restoration node launches
    [int]$WatchSeconds = 150,
    # More D1_KEY=VALUE server settings for every run. {FIXTURES} and {OUT} are replaced with the
    # fixtures folder and the activity's output folder.
    [string[]]$ExtraServer = @(),
    # Label for the results column `setup` (which server settings this pass used).
    [string]$Setup = 'worlds',
    [int]$BootTimeoutSeconds = 360
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$fixtures = Join-Path $root 'third_party\d1reimagined-source\ps4\fixtures\56578'
$pwsh = Join-Path $root '.toolchains\pwsh-7.7.0\pwsh.exe'
$drive = Join-Path $PSScriptRoot 'Drive-D1.ps1'
$emuLog = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
$surveyDir = Join-Path $root 'gamedata\survey'
$resultsCsv = Join-Path $surveyDir 'results.csv'
New-Item -ItemType Directory -Force $surveyDir | Out-Null

$names = @{}
Get-Content (Join-Path $fixtures 'worlds\activities.tsv') | ForEach-Object {
    $p = $_ -split "`t"
    if ($p.Count -ge 11 -and $p[0] -match '^\d+$') { $names[[int]$p[0]] = [pscustomobject]@{ Name = $p[2]; Type = $p[3]; World = $p[4]; Status = $p[10] } }
}

function Get-RunFolder([string]$name) {
    $base = (New-Object -ComObject Scripting.FileSystemObject).GetFolder((Join-Path $root 'gamedata\d1r-workspace')).ShortPath
    Get-ChildItem (Join-Path $base 'cfw-staging\contained-boot') -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like "*-$name" } | Sort-Object Name | Select-Object -Last 1
}
function Get-LabProcesses { @(Get-Process shadps4, d1-responder, shadnet-server, d1-activity-host -ErrorAction SilentlyContinue) }
function Stop-Session([string]$name) {
    $run = Get-RunFolder $name
    if ($run) { New-Item -ItemType File -Path (Join-Path $run.FullName 'stop') -Force | Out-Null }
    $deadline = (Get-Date).AddSeconds(120)
    while ((Get-LabProcesses).Count -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 2 }
    if ((Get-LabProcesses).Count) { throw "Session $name did not stop" }
}
function Get-States { @(Select-String -LiteralPath $emuLog -Pattern "Entering state '([^']+)'" -ErrorAction SilentlyContinue | ForEach-Object { $_.Matches[0].Groups[1].Value }) }
function Wait-State([string]$state, [int]$seconds) {
    $deadline = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $deadline) {
        if ((Get-States) -contains $state) { return $true }
        if (-not (Get-Process shadps4 -ErrorAction SilentlyContinue) -and (Get-Date) -gt $deadline.AddSeconds(-$seconds + 60)) { return $false }
        Start-Sleep -Seconds 2
    }
    $false
}

$indexes = @($Activities | ForEach-Object { $_ -split '[,\s]+' } | Where-Object { $_ } | ForEach-Object { [int]$_ })
$unknown = @($indexes | Where-Object { -not $names.ContainsKey($_) })
if ($unknown.Count) { throw "Not an activity index: $($unknown -join ', ')" }
foreach ($index in $indexes) {
    $info = $names[$index]
    $out = Join-Path $surveyDir "$index"
    New-Item -ItemType Directory -Force $out | Out-Null
    $session = "survey-$index-" + (Get-Date).ToString('HHmmss')
    Write-Host "=== activity $index $($info.Name) [$($info.World)] ===" -ForegroundColor Cyan
    if ((Get-LabProcesses).Count) { throw 'A session is already running' }
    $result = [ordered]@{ index = $index; name = $info.Name; type = $info.Type; world = $info.World; world_state = $info.Status
        reached_orbit = $false; launched = $false; states_after_launch = ''; last_state = ''; game_alive = $false
        game_messages = ''; host_served = ''; verdict = ''; setup = $Setup; session = $session }

    $extra = @("D1_AH_WORLDS=$fixtures\worlds", "D1_AH_WORLDS_ACTIVITIES=$index")
    if ($index -ne $MenuActivity) { $extra += "D1_AH_ACTIVITY_REMAP=${MenuActivity}:$index" }
    foreach ($kv in $ExtraServer) { $extra += $kv.Replace('{FIXTURES}', $fixtures).Replace('{OUT}', $out) }
    $argList = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$(Join-Path $PSScriptRoot 'Play-Destiny.ps1')`"", '-Name', $session, '-ServerExtra', "`"$($extra -join ',')`"")
    $launcher = Start-Process -FilePath $pwsh -ArgumentList $argList -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput (Join-Path $out 'launcher.out.txt') -RedirectStandardError (Join-Path $out 'launcher.err.txt')
    try {
        Start-Sleep -Seconds 15
        if (Wait-State 'setup:orbit' $BootTimeoutSeconds) {
            $result.reached_orbit = $true
            # The activity host prepares its lists before it listens (2.5 min for a cinematic's
            # schedule). Launching earlier fails with "error connecting to bap" / "currant".
            $hostDeadline = (Get-Date).AddSeconds(480)
            $listening = $false
            while (-not $listening -and (Get-Date) -lt $hostDeadline) {
                $run = Get-RunFolder $session
                $hostLog = if ($run) { Join-Path $run.FullName 'activity-host.log' } else { $null }
                $listening = $hostLog -and (Test-Path -LiteralPath $hostLog) -and
                    [bool](Select-String -LiteralPath $hostLog -Pattern 'activity-host listening' -Quiet)
                if (-not $listening) { Start-Sleep -Seconds 3 }
            }
            if (-not $listening) { Write-Warning "activity host not listening after 480 s; launching anyway" }
            Start-Sleep -Seconds 10
            # News pop-ups (Enter confirms each; Esc backs out of anything a spare Enter opened).
            & $drive -OutDir $out -Steps 'key:Return', 'wait:4', 'key:Return', 'wait:4', 'key:Return', 'wait:4', 'key:Escape', 'wait:3', 'shot:1-orbit'
            & $drive -OutDir $out -Steps 'click:350,805', 'wait:7', 'click:960,830', 'wait:7', 'move:1034,717', 'wait:2', 'shot:2-node', 'click:1034,717', 'wait:7', 'shot:3-lobby'
            $before = (Get-States).Count
            & $drive -OutDir $out -Steps 'click:1584,820', 'wait:3', 'key:Return', 'wait:2'
            $result.launched = $true
            # A frame at 20 s, 60 s, then every 45 s to the end of the watch.
            $shots = @(20, 60) + @(for ($t = 105; $t -lt $WatchSeconds; $t += 45) { $t }) + @($WatchSeconds)
            $shots = @($shots | Where-Object { $_ -le $WatchSeconds } | Select-Object -Unique)
            $elapsed = 0
            foreach ($t in $shots) {
                Start-Sleep -Seconds ($t - $elapsed); $elapsed = $t
                if (Get-Process shadps4 -ErrorAction SilentlyContinue) { & $drive -OutDir $out -Steps ("shot:4-after-{0:000}s" -f $t) }
            }
            $states = Get-States
            $after = @($states | Select-Object -Skip $before)
            $result.states_after_launch = ($after -join ' > ')
            $result.last_state = if ($states.Count) { $states[-1] } else { '' }
            $states | Set-Content -LiteralPath (Join-Path $out 'states.txt')
        }
        $result.game_alive = [bool](Get-Process shadps4 -ErrorAction SilentlyContinue)
        # The game's own complaints (its log sink goes to the emulator log as Tty lines).
        $msgs = @(Select-String -LiteralPath $emuLog -Pattern "error\.[a-z_]+|halt information|RELEASE_VHALT|is PUBLIC but not yet connected|cinematic_started|cinematic_finished|\b(marionberry|turtle|baboon|weasel|bee|centipede|beaver)\b" -ErrorAction SilentlyContinue |
            ForEach-Object { $_.Matches[0].Value } | Group-Object | ForEach-Object { "$($_.Name) x$($_.Count)" })
        $result.game_messages = ($msgs -join '; ')
        $run = Get-RunFolder $session
        if ($run) {
            $hostLog = Join-Path $run.FullName 'activity-host.log'
            if (Test-Path -LiteralPath $hostLog) {
                $lines = @(Get-Content -LiteralPath $hostLog -Encoding utf8 | Where-Object { $_ -match 'D1_AH_WORLDS|REMAP|not served|launched|join|membership|in_world|ERROR|WARN' })
                $lines | Select-Object -Last 60 | Set-Content -LiteralPath (Join-Path $out 'host.txt') -Encoding utf8
                $served = $lines | Where-Object { $_ -match 'D1_AH_WORLDS .*activities served' } | Select-Object -Last 1
                if ($served -match '(\d+) activities served from generated worlds') { $result.host_served = "$($Matches[1]) generated" }
                if ($lines | Where-Object { $_ -match "activity $index not served" }) { $result.host_served = 'not served' }
            }
        }
        $result.verdict =
            if (-not $result.reached_orbit) { 'boot failed' }
            elseif (-not $result.game_alive) { 'game ended' }
            elseif ($result.states_after_launch -match 'in_world') { 'entered world' }
            elseif ($result.game_messages -match 'PUBLIC but not yet connected') { 'stuck loading: waiting for a public area' }
            elseif ($result.states_after_launch) { 'left orbit, not in world' }
            else { 'stayed in orbit' }
    } finally {
        Stop-Session $session
        if (-not $launcher.HasExited) { $launcher.WaitForExit(30000) | Out-Null }
    }
    $row = [pscustomobject]$result
    $row | Format-List index, name, world, verdict, states_after_launch, game_messages, host_served
    if (Test-Path -LiteralPath $resultsCsv) { $row | Export-Csv -LiteralPath $resultsCsv -Append -NoTypeInformation -Encoding utf8 }
    else { $row | Export-Csv -LiteralPath $resultsCsv -NoTypeInformation -Encoding utf8 }
}
