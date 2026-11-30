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
    [int]$Minutes = 90,
    # Extra D1_KEY=VALUE settings for the stand-in servers, appended after the served session's own
    # (for example D1_AH_WORLDS=<folder> or D1_AH_ACTIVITY_REMAP=164:166).
    [string[]]$ServerExtra = @(),
    # The served Guardian profile and unlock-flag list (empty: d1-lab-served.ps1's defaults, the
    # geared level 40 Guardian with the Director open).
    [string]$Profile = '',
    [string]$UnlockFlags = ''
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
# Every location upstream's scripts look up, set here so that nothing depends on
# %APPDATA%\d1reimagined\paths.json being found (a launch from Play Destiny.cmd failed with
# "the D1 root folder is not set" although that file existed).
$env:D1_ROOT = Join-Path $root 'gamedata\d1r-root'
$env:D1_SHADPS4 = Join-Path $root 'build\shadps4'
$env:D1_WORKSPACE = Join-Path $root 'gamedata\d1r-workspace'
$env:D1_STAGING = Join-Path $env:D1_WORKSPACE 'cfw-staging'
New-Item -ItemType Directory -Force (Join-Path $env:D1_ROOT 'tools'), $env:D1_STAGING | Out-Null

# Upstream passes some server arguments (the TLS certificate paths, below the workspace) to
# Start-Process unquoted, which breaks on a path with a space. Use the workspace's 8.3 short path.
$ws = $env:D1_WORKSPACE
if ($ws -match ' ') {
    $short = (New-Object -ComObject Scripting.FileSystemObject).GetFolder($ws).ShortPath
    if ($short -match ' ') { throw "Workspace path has a space and no 8.3 short name: $ws" }
    $env:D1_WORKSPACE = $short
    $env:D1_STAGING = Join-Path $short 'cfw-staging'
}

# The activity host runs the client's own message codec from the plain ELF (tools\self_to_elf.py
# makes it from eboot.bin; tools\validate_executable.py checks it against the pinned hash).
$registry = Get-Content -LiteralPath (Join-Path $env:D1_WORKSPACE 'capture-rig\builds.json') -Raw | ConvertFrom-Json
$elf = Join-Path $env:D1_WORKSPACE $registry.builds.($registry.default).eboot
if (-not (Test-Path -LiteralPath $elf)) { throw "Missing analysis image $elf (run tools\self_to_elf.py on eboot.bin)" }
$env:D1_EBOOT = $elf

# The game's own libraries ship in its dump beside eboot.bin; the emulator aborts without them.
$gameDir = Join-Path $env:D1_WORKSPACE $registry.builds.($registry.default).game_dir
$missingPrx = @('libc.prx', 'libSceFios2.prx') | Where-Object { -not (Test-Path -LiteralPath (Join-Path $gameDir "sce_module\$_")) }
# The game halts itself ("failed to read sku config") without this signed file from the dump root.
if (-not (Test-Path -LiteralPath (Join-Path $gameDir 'sku_config.txt'))) {
    throw "Missing $gameDir\sku_config.txt (copy it from the root of your CUSA00219 dump, beside eboot.bin)"
}
if ($missingPrx) { throw "Missing from $gameDir\sce_module: $($missingPrx -join ', ') (copy the sce_module folder from your CUSA00219 dump)" }
$patch = Join-Path $upstream 'ps4\patches\CUSA00219-56578-lab-orbit.xml'
$served = @{ Name = $Name; Minutes = $Minutes; ClientPatch = $patch; Extra = $ServerExtra }
if ($Profile) { $served.Profile = $Profile }
if ($UnlockFlags) { $served.UnlockFlags = $UnlockFlags }
& (Join-Path $launcher 'd1-lab-served.ps1') @served
