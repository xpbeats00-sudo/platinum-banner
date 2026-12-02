<#
.SYNOPSIS
  Companion to a hand-played A Guardian Rises session: makes the end-of-mission pushes that
  D1 Reimagined's unattended route makes (lab/tower-route/postgame5.sh at 834bbbb), at the same
  moments, read from the activity server's log. It sends no input and reads no game memory.
.DESCRIPTION
  Play-Destiny.ps1 -Session guardian-rises starts this in the background. Moments and pushes:
    the Divide reached (slice set 96)   profile: activity 164 active, XP 0
    Dock 13 reached (slice set 104)     profile: activity 164 active, XP 900
    the outro over                      profile: mission complete, XP 900, the Arcadia owned
                                        (with its inventory item); 20 s later the scoreboard,
                                        15 s later phase 7, which brings up the post-game screens.
  "The outro over" is upstream's rule: four mission steps after the last squad count reads zero.
  Then the player holds CONTINUE (about 3 s) to leave for the Tower.
  Everything it does is written to <session folder>\guardian-rises-watch.log.
#>
param(
    [Parameter(Mandatory)][string]$Name,
    [Parameter(Mandatory)][string]$Fixtures,
    [Parameter(Mandatory)][string]$Staging,
    [Parameter(Mandatory)][string]$BootRoot,
    [int]$StartTimeoutSeconds = 900
)
$ErrorActionPreference = 'Stop'

# The session folder appears when the servers start.
$deadline = (Get-Date).AddSeconds($StartTimeoutSeconds)
$dir = $null
while (-not $dir) {
    $dir = Get-ChildItem -LiteralPath $BootRoot -Directory -Filter "*-$Name" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $dir) { if ((Get-Date) -gt $deadline) { exit 2 }; Start-Sleep -Seconds 3 }
}
$hostLog = Join-Path $dir.FullName 'activity-host.log'
$log = Join-Path $dir.FullName 'guardian-rises-watch.log'
function Note([string]$text) { Add-Content -LiteralPath $log -Value ("{0} {1}" -f (Get-Date).ToString('HH:mm:ss'), $text) -Encoding utf8 }
Note "watching $hostLog"

# The control file's line is split at spaces, so paths in it are given in their short form.
$fso = New-Object -ComObject Scripting.FileSystemObject
function Short([string]$p) { $fso.GetFile($p).ShortPath }

$post = Join-Path $Fixtures 'postgame'
$need = @{
    xp0        = Join-Path $post 'profile-active164-xp0.draft.bin'
    xp900      = Join-Path $post 'profile-active164-xp900.draft.bin'
    owned      = Join-Path $post 'arcadia-profile-xp900-owned.draft.bin'
    item       = Join-Path $post 'arcadia-3517-inventory.draft.bin'
    scoreboard = Join-Path $post 'agr-postgame-scoreboard-arcadia-ratio30.draft.txt'
    phase7     = Join-Path $Fixtures 'mission\agr-postgame-phase7.draft.txt'
}
foreach ($k in $need.Keys) { if (-not (Test-Path -LiteralPath $need[$k])) { Note "MISSING $k : $($need[$k]); stopping"; exit 3 } }

function Wait-Consumed([string]$path, [int]$seconds, [string]$what) {
    for ($i = 0; $i -lt $seconds; $i++) { if (-not (Test-Path -LiteralPath $path)) { Note "$what taken by the server"; return $true }; Start-Sleep -Seconds 1 }
    Note "$what NOT taken after $seconds s"; return $false
}
function Push-Profile([string]$file, [string]$what) {
    Copy-Item -LiteralPath $file -Destination (Join-Path $Staging 'profile-push.bin') -Force
    [void](Wait-Consumed (Join-Path $Staging 'profile-push.bin') 120 "profile push ($what)")
}
function Publish([string]$file, [string]$what) {
    $control = Join-Path $Staging 'ah-control.txt'
    [IO.File]::WriteAllText($control, "clients 0x4786c0e0 $(Short $file)`n", [Text.Encoding]::ASCII)
    [void](Wait-Consumed $control 120 "list ($what)")
}

$state = @{ divide = $false; dock = $false; zero = $false; stepsAfterZero = 0; done = $false; quick = $false }
$seenAlive = $false
$pos = 0L
$carry = ''
while ($true) {
    $alive = @(Get-Process -Name 'd1-activity-host' -ErrorAction SilentlyContinue).Count -gt 0
    $lines = @()
    if (Test-Path -LiteralPath $hostLog) {
        $fs = [IO.File]::Open($hostLog, 'Open', 'Read', 'ReadWrite,Delete')
        try {
            if ($fs.Length -gt $pos) {
                [void]$fs.Seek($pos, 'Begin')
                $buf = New-Object byte[] ($fs.Length - $pos)
                $n = $fs.Read($buf, 0, $buf.Length); $pos += $n
                $text = $carry + [Text.Encoding]::UTF8.GetString($buf, 0, $n)
                $cut = $text.LastIndexOf("`n")
                if ($cut -ge 0) { $lines = $text.Substring(0, $cut) -split "`n"; $carry = $text.Substring($cut + 1) } else { $carry = $text }
            }
        } finally { $fs.Dispose() }
    }
    foreach ($line in $lines) {
        if (-not $state.divide -and $line -match 'client is now in slice set 96\b') {
            $state.divide = $true; Note 'the Divide reached'; Push-Profile $need.xp0 'activity 164, XP 0'
        }
        if (-not $state.dock -and $line -match 'client is now in slice set 104\b') {
            $state.dock = $true; Note 'Dock 13 reached'; Push-Profile $need.xp900 'activity 164, XP 900'
        }
        if ($line -match 'is exactly zero') { if (-not $state.zero) { Note 'last squads read zero' }; $state.zero = $true }
        elseif ($state.zero -and $line -match 'mission step \d+ at ') { $state.stepsAfterZero++ }
        # A schedule that completes the mission by a step (upstream's quick stand-in,
        # lab-agr-quick-then-reveal-steps.txt) has no last fight: its completion step is the cue.
        if ($line -match 'activity 0x6e0dae89 complete') { Note 'the schedule completed the mission'; $state.quick = $true }
    }
    if ((($state.zero -and $state.stepsAfterZero -ge 4) -or $state.quick) -and -not $state.done) {
        $state.done = $true
        Note 'the outro is over: pushing the completed profile and the Arcadia'
        Start-Sleep -Seconds 5
        if ($state.quick) {
            # The quick schedule skips the Breach, so the rifle was never picked up. The completed
            # profile equips it, and the client looks every equipped item up in the inventory: a
            # missing one faulted (eboot+0x573be6 read +0x58 of the null result, session
            # route-fault1). Grant it first, as the Breach pickup does (D1_LOOT_GRANT).
            $ch = Join-Path $Fixtures 'characters'
            Copy-Item -LiteralPath (Join-Path $ch 'grants\khvostov-3598.bin') -Destination (Join-Path $Staging 'profile-push.item') -Force
            [IO.File]::WriteAllText((Join-Path $Staging 'profile-push.soid'), "d100000000000401`n", [Text.Encoding]::ASCII)
            Push-Profile (Join-Path $ch 'grants\profile-tutorial-th.bin') 'the rifle (skipped Breach)'
            Start-Sleep -Seconds 5
        }
        Copy-Item -LiteralPath $need.item -Destination (Join-Path $Staging 'profile-push.item') -Force
        [IO.File]::WriteAllText((Join-Path $Staging 'profile-push.soid'), "d1000000000003f1`n", [Text.Encoding]::ASCII)
        Push-Profile $need.owned 'mission complete, XP 900, Arcadia owned'
        Start-Sleep -Seconds 20
        Publish $need.scoreboard 'scoreboard'
        Start-Sleep -Seconds 15
        Publish $need.phase7 'phase 7'
        Note 'post-game screens published. Hold CONTINUE for about 3 s to leave for the Tower.'
    }
    if ($alive) { $seenAlive = $true }
    elseif ($seenAlive) { Note 'the activity server has stopped; watcher ends'; break }
    elseif ((Get-Date) -gt $deadline) { Note 'the activity server never started; watcher ends'; break }
    Start-Sleep -Seconds 2
}
