<#
.SYNOPSIS
  Starts the orbit session, opens the character screen and saves a picture of it after -WaitSeconds,
  to see whether the Guardian's model appears there. Takes the keyboard for about two minutes and
  stops the session afterwards.
#>
param(
    [string]$UnlockFlags = '',
    [string]$Name = ('charpage-' + (Get-Date).ToString('HHmmss')),
    [int]$WaitSeconds = 25,
    [string[]]$ServerExtra = @()
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$pwsh = Join-Path $root '.toolchains\pwsh-7.7.0\pwsh.exe'
$log = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
$drive = Join-Path $PSScriptRoot 'Drive-D1.ps1'
$out = Join-Path $root "gamedata\survey\$Name"
New-Item -ItemType Directory -Force $out | Out-Null
$playArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$(Join-Path $PSScriptRoot 'Play-Destiny.ps1')`"", '-Name', $Name)
if ($UnlockFlags) { $playArgs += '-UnlockFlags', $UnlockFlags }
if ($ServerExtra.Count) { $playArgs += '-ServerExtra', "`"$($ServerExtra -join ',')`"" }
$game = Start-Process $pwsh -WindowStyle Hidden -PassThru -ArgumentList $playArgs
try {
    $deadline = (Get-Date).AddSeconds(300); Start-Sleep -Seconds 25
    while (-not ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'setup:orbit'" -Quiet))) {
        if ((Get-Date) -gt $deadline -or $game.HasExited) { throw 'Orbit was not reached.' }
        if ((Test-Path $log) -and (Select-String -LiteralPath $log -Pattern "Entering state 'bootflow:start'" -Quiet)) { & $drive -Steps 'key:Return' | Out-Null }
        Start-Sleep -Seconds 4
    }
    # The news pop-ups come up one after another, each after a "Please wait"; Enter confirms one.
    & $drive -OutDir $out -Steps 'wait:20', 'key:Return', 'wait:6', 'key:Return', 'wait:6', 'key:Return', 'wait:6', 'key:Return', 'wait:6',
        'key:Escape', 'wait:5', 'key:Escape', 'wait:5', 'key:I', "wait:$WaitSeconds", 'shot:character'
    "picture: $out\character.png"
} finally {
    $run = Get-ChildItem (Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot') -Directory -Filter "*-$Name" -ErrorAction SilentlyContinue | Select-Object -Last 1
    if ($run) { New-Item -ItemType File -Path (Join-Path $run.FullName 'stop') -Force | Out-Null }
    [void]$game.WaitForExit(120000)
}
