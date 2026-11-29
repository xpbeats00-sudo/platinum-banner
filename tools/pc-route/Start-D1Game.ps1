<#
.SYNOPSIS
  Boots the original Destiny (PS4, build 56578) in the D1 Reimagined shadPS4 fork with the
  stand-in servers running as Windows programs (upstream's "served" lab session).
.DESCRIPTION
  Runs upstream's tools\ps4_setup\d1-lab-served.ps1 -> Start-D1ContainedBoot.ps1 unchanged except
  for one line: upstream hardcodes Git for Windows' old openssl location (mingw64); this wrapper
  substitutes the openssl.exe that this machine's Git actually ships. The adjusted copies are
  written to gamedata\d1r-launcher (git-ignored); the submodule is never modified.

  Upstream's launcher refuses to start unless the emulator is contained (firewall block, lab
  adapter 10.77.0.2, hosts redirects); run tools\pc-route\Enable-D1LabNetwork.cmd as administrator
  once first. Paths come from %APPDATA%\d1reimagined\paths.json.

  You play with the keyboard/pad yourself (-OperatorInput). Evidence and logs go to
  gamedata\d1r-staging (<Name>.console) and the run folder named there.
.EXAMPLE
  .\.toolchains\pwsh-7.7.0\pwsh.exe -File tools\pc-route\Start-D1Game.ps1 -Name first
#>
param(
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,64}$')][string]$Name,
    [int]$Minutes = 90
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$upstream = Join-Path $root 'third_party\d1reimagined-source'
$setup = Join-Path $upstream 'tools\ps4_setup'
$launcher = Join-Path $root 'gamedata\d1r-launcher'

$git = (Get-Command git -ErrorAction Stop).Source
$openssl = @('ucrt64', 'mingw64', 'clang64') | ForEach-Object { Join-Path (Split-Path (Split-Path $git)) "$_\bin\openssl.exe" } |
    Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $openssl) { throw "No openssl.exe found beside Git ($git)" }

New-Item -ItemType Directory -Force $launcher | Out-Null
foreach ($f in 'D1Paths.ps1', 'd1-hosts.txt', 'd1-lab-served.ps1', 'Start-D1ContainedBoot.ps1') {
    Copy-Item -LiteralPath (Join-Path $setup $f) -Destination (Join-Path $launcher $f) -Force
}
$boot = Join-Path $launcher 'Start-D1ContainedBoot.ps1'
$old = "'C:\Program Files\Git\mingw64\bin\openssl.exe'"
$text = [IO.File]::ReadAllText($boot)
if (-not $text.Contains($old)) { throw 'Upstream launcher changed: the openssl line was not found; review before running.' }
[IO.File]::WriteAllText($boot, $text.Replace($old, "'$openssl'"))

# The copies live outside the repository, so point the repository-relative locations back at it.
$env:D1_FIXTURES = Join-Path $upstream 'ps4\fixtures\56578'
$patch = Join-Path $upstream 'ps4\patches\CUSA00219-56578-lab-orbit.xml'
& (Join-Path $launcher 'd1-lab-served.ps1') -Name $Name -Minutes $Minutes -ClientPatch $patch
