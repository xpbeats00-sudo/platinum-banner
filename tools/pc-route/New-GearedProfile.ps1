<#
.SYNOPSIS
  Builds the geared Guardian's profile with the new-character completion flags set, so that the
  character screen shows the Guardian and the primary weapon slot is open.
.DESCRIPTION
  Seen 2026-11-29: with upstream's profile-geared-385-director-c.bin the character screen never
  draws the Guardian (a spinner stays) and all three weapon slots are padlocked. In the profile
  the mission route ends with (postgame/arcadia-profile-xp900-owned.draft.bin) the Guardian is
  drawn. Decoded with d1-oracle, the two differ in their completion flags: the geared profile has
  65 set, the other has the same 65 and 29 more, one of which is the flag the Breach rifle pickup
  sets (grants/profile-tutorial-th.bin against profile-tutorial-t.bin: one byte, object +0x5627).

  This script decodes both, sets in the geared profile every completion flag the mission-route
  profile has (and nothing else: gear, level and progress stay the geared Guardian's), re-encodes
  it with the client's own encoder (d1-oracle) and checks that it decodes back identically.

  Needs d1-oracle.exe (built from upstream's ps4/d1-server) and the owner's eboot.elf. Writes only
  to the staging folder.
#>
param(
    [string]$OutFile = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$fx = Join-Path $root 'third_party\d1reimagined-source\ps4\fixtures\56578'
$ws = Join-Path $root 'gamedata\d1r-workspace'
$oracle = Join-Path $ws 'd1-server\target\release\d1-oracle.exe'
$stage = Join-Path $root 'gamedata\d1r-staging\profile'
if (-not $OutFile) { $OutFile = Join-Path $stage 'profile-geared-unlocked.bin' }
if (-not (Test-Path -LiteralPath $oracle)) { throw "d1-oracle.exe is not built ($oracle)" }
$registry = Get-Content -LiteralPath (Join-Path $ws 'capture-rig\builds.json') -Raw | ConvertFrom-Json
$env:D1_EBOOT = Join-Path $ws $registry.builds.($registry.default).eboot
if (-not (Test-Path -LiteralPath $env:D1_EBOOT)) { throw "Missing $env:D1_EBOOT" }
New-Item -ItemType Directory -Force $stage | Out-Null
$tag = '0x80801743'   # the family-4/type-1 character profile
function Invoke-Oracle([string[]]$arguments) {
    Push-Location $ws
    try { $text = & $oracle @arguments 2>&1 | Out-String } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { throw "d1-oracle $($arguments -join ' ') failed:`n$text" }
    $text
}
$gearedObj = Join-Path $stage 'geared.obj'; $routeObj = Join-Path $stage 'route.obj'
[void](Invoke-Oracle @('object', '--tag', $tag, '--decode-file', (Join-Path $fx 'characters\profile-geared-385-director-c.bin'), '--out-obj', $gearedObj))
[void](Invoke-Oracle @('object', '--tag', $tag, '--decode-file', (Join-Path $fx 'postgame\arcadia-profile-xp900-owned.draft.bin'), '--out-obj', $routeObj))
$geared = [IO.File]::ReadAllBytes($gearedObj); $route = [IO.File]::ReadAllBytes($routeObj)
if ($geared.Length -ne $route.Length) { throw 'The two decoded profiles differ in size.' }
# The completion flags are one byte each (2 = complete). Their array is found from the data, not
# from a fixed offset: the stretch between the first and the last byte that is 2 in either
# profile, inside the object's last third, where every byte is 0, 1 or 2. Only 2 is copied.
$from = [int]($geared.Length * 2 / 3); $first = -1; $last = -1
for ($i = $from; $i -lt $geared.Length; $i++) { if ($geared[$i] -eq 2 -or $route[$i] -eq 2) { if ($first -lt 0) { $first = $i }; $last = $i } }
if ($first -lt 0) { throw 'No completion flags were found.' }
$set = 0; $lost = 0
for ($i = $first; $i -le $last; $i++) {
    if ($geared[$i] -gt 2 -or $route[$i] -gt 2) { throw ('Unexpected value in the flag array at +0x{0:x}' -f $i) }
    if ($route[$i] -eq 2 -and $geared[$i] -ne 2) { $geared[$i] = 2; $set++ }
    if ($route[$i] -ne 2 -and $geared[$i] -eq 2) { $lost++ }
}
$newObj = Join-Path $stage 'geared-unlocked.obj'
[IO.File]::WriteAllBytes($newObj, $geared)
[void](Invoke-Oracle @('object', '--tag', $tag, '--obj-file', $newObj, '--out', $OutFile))
$check = Join-Path $stage 'check.obj'
[void](Invoke-Oracle @('object', '--tag', $tag, '--decode-file', $OutFile, '--out-obj', $check))
if ((Get-FileHash $check).Hash -ne (Get-FileHash $newObj).Hash) { throw 'The new profile does not decode back to what was encoded.' }
"Geared profile: $set completion flags added (array +0x$('{0:x}' -f $first)..+0x$('{0:x}' -f $last); $lost geared-only flags kept); written to $OutFile"
