<#
.SYNOPSIS
  Read-only readiness check for running the original PS4 client on this PC
  through the D1 Reimagined route, using the all-Windows path (no WSL).
.DESCRIPTION
  Checks every input against the values pinned in upstream's build registry
  (third_party\d1reimagined-source\ps4\capture-rig\builds.json). Changes
  nothing: no files written outside -Report, no network, no system settings.
  Works on Windows PowerShell 5.1.

  Private inputs you supply are expected under gamedata\ (git-ignored):
    gamedata\packages\*.pkg                 content packages (have)
    gamedata\CUSA00219\eboot.bin            launch image
    gamedata\CUSA00219\sce_sys\param.sfo    title metadata
    gamedata\eboot.elf                      decrypted ELF for analysis tools
    gamedata\sys_modules\*                  your console's system modules
.EXAMPLE
  .\tools\pc-route\Test-PcRouteReadiness.ps1
#>
param(
    [string]$Build = 'later-56578',
    [string]$Report = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$registry = Join-Path $root 'third_party\d1reimagined-source\ps4\capture-rig\builds.json'
$entry = (Get-Content -LiteralPath $registry -Raw | ConvertFrom-Json).builds.$Build
if (-not $entry) { throw "Build '$Build' is not in $registry" }

$checks = New-Object System.Collections.Generic.List[object]
function Add-Check([string]$Name, [string]$Status, [string]$Detail, [string]$Owner) {
    # Status: PASS | FAIL | WARN.  Owner: who can fix it.
    $checks.Add([pscustomobject]@{ Name = $Name; Status = $Status; Owner = $Owner; Detail = $Detail })
}
function Test-Hashed([string]$Name, [string]$Path, [string]$Sha256, [long]$Bytes) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        Add-Check $Name 'FAIL' "missing: $Path (expect $Bytes bytes, sha256 $Sha256)" 'you'
        return
    }
    $len = (Get-Item -LiteralPath $Path).Length
    $hash = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($hash -eq $Sha256 -and $len -eq $Bytes) { Add-Check $Name 'PASS' "$len bytes, sha256 matches" 'you' }
    else { Add-Check $Name 'FAIL' "found $len bytes sha256 $hash; expected $Bytes bytes sha256 $Sha256" 'you' }
}

# --- Built here -------------------------------------------------------------
$emu = Join-Path $root 'build\shadps4\shadPS4.exe'
if (Test-Path -LiteralPath $emu) { Add-Check 'Emulator (shadPS4 fork)' 'PASS' $emu 'project' }
else { Add-Check 'Emulator (shadPS4 fork)' 'FAIL' 'not built: run tools\build-shadps4.ps1' 'project' }

$bin = Join-Path $root 'third_party\d1reimagined-source\ps4\d1-server\target\release'
foreach ($exe in 'shadnet-server.exe', 'd1-responder.exe', 'd1-activity-host.exe', 'd1-pkg.exe') {
    $p = Join-Path $bin $exe
    if (Test-Path -LiteralPath $p) { Add-Check "Service: $exe" 'PASS' 'built for Windows' 'project' }
    else { Add-Check "Service: $exe" 'FAIL' "not built: cargo build --release -p $($exe -replace '\.exe$','')" 'project' }
}

# --- Supplied content -------------------------------------------------------
$pkgDir = Join-Path $root 'gamedata\packages'
$pkgs = @(Get-ChildItem -LiteralPath $pkgDir -Filter '*.pkg' -File -ErrorAction SilentlyContinue)
if ($pkgs.Count -gt 0) { Add-Check 'Content packages' 'PASS' "$($pkgs.Count) files in gamedata\packages" 'you' }
else { Add-Check 'Content packages' 'FAIL' "none in $pkgDir" 'you' }

$wantBuild = ($entry.build_label -split '\.')[0]
$newest = 0
foreach ($f in $pkgs) {
    $fs = [System.IO.File]::OpenRead($f.FullName)
    try { $buf = New-Object byte[] 0x1c; [void]$fs.Read($buf, 0, $buf.Length) } finally { $fs.Dispose() }
    $b = [BitConverter]::ToUInt32($buf, 0x18)
    if ($b -gt $newest) { $newest = $b }
}
if ($pkgs.Count -gt 0) {
    if ("$newest" -eq $wantBuild) { Add-Check 'Content build matches target' 'PASS' "newest content build $newest = $($entry.build_label)" 'you' }
    else { Add-Check 'Content build matches target' 'FAIL' "newest content build $newest, target is $wantBuild" 'you' }
}

# --- Private inputs only the owner can supply --------------------------------
Test-Hashed 'Launch image eboot.bin' (Join-Path $root 'gamedata\CUSA00219\eboot.bin') $entry.launch_sha256 $entry.launch_bytes
Test-Hashed 'Analysis image eboot.elf' (Join-Path $root 'gamedata\eboot.elf') $entry.eboot_sha256 $entry.eboot_bytes

$sfo = Join-Path $root 'gamedata\CUSA00219\sce_sys\param.sfo'
if (Test-Path -LiteralPath $sfo) { Add-Check 'Title metadata (sce_sys\param.sfo)' 'PASS' $sfo 'you' }
else { Add-Check 'Title metadata (sce_sys\param.sfo)' 'FAIL' "missing: $sfo" 'you' }

$mods = @(Get-ChildItem -LiteralPath (Join-Path $root 'gamedata\sys_modules') -File -ErrorAction SilentlyContinue)
if ($mods.Count -ge 26) {
    Add-Check 'Console system modules' 'WARN' "$($mods.Count) files present; upstream documents 26 (firmware 10.01) or 37 (firmware 11.00) and ships no name/hash list, so contents cannot be verified here" 'you'
} else {
    Add-Check 'Console system modules' 'FAIL' "$($mods.Count) files in gamedata\sys_modules; upstream documents 26 (firmware 10.01) or 37 (firmware 11.00)" 'you'
}

# --- Machine ----------------------------------------------------------------
if (Test-Path "$env:SystemRoot\System32\vulkan-1.dll") { Add-Check 'Vulkan runtime' 'PASS' 'vulkan-1.dll present' 'machine' }
else { Add-Check 'Vulkan runtime' 'FAIL' 'vulkan-1.dll not found; install a current GPU driver' 'machine' }

if (Get-Command pwsh -ErrorAction SilentlyContinue) { Add-Check 'PowerShell 7 (pwsh)' 'PASS' 'found' 'machine' }
else { Add-Check 'PowerShell 7 (pwsh)' 'FAIL' "not installed; upstream's launch scripts use PowerShell 7 syntax" 'machine (needs your OK)' }

$labIp = '10.77.0.2'
if (Get-NetIPAddress -IPAddress $labIp -AddressFamily IPv4 -ErrorAction SilentlyContinue) {
    Add-Check "Lab address $labIp" 'PASS' 'present; servers can bind to it without WSL' 'machine'
} else {
    Add-Check "Lab address $labIp" 'FAIL' "absent; upstream's d1-lab-net.ps1 adds it (administrator)" 'machine (needs your OK)'
}

try {
    # "No matching rules" is an ordinary negative result, not a query failure.
    $rules = @(Get-NetFirewallRule -PolicyStore ActiveStore -Direction Outbound -Action Block -Enabled True -ErrorAction SilentlyContinue |
        Get-NetFirewallApplicationFilter -ErrorAction SilentlyContinue | Where-Object { $_.Program -eq $emu })
    if ($rules.Count -gt 0) { Add-Check 'Emulator outbound traffic blocked' 'PASS' 'firewall rule present for this exact executable' 'machine' }
    else { Add-Check 'Emulator outbound traffic blocked' 'FAIL' 'no outbound block rule for build\shadps4\shadPS4.exe (administrator)' 'machine (needs your OK)' }
} catch { Add-Check 'Emulator outbound traffic blocked' 'FAIL' "could not query firewall: $($_.Exception.Message)" 'machine (needs your OK)' }

if (@(Get-Process shadPS4 -ErrorAction SilentlyContinue).Count -eq 0) { Add-Check 'No emulator already running' 'PASS' '' 'machine' }
else { Add-Check 'No emulator already running' 'FAIL' 'close the running shadPS4 first' 'machine' }

# --- Upstream state worth knowing --------------------------------------------
if (-not $entry.addresses_valid) {
    Add-Check 'Upstream address table for this build' 'WARN' "builds.json marks $Build addresses_valid=false; upstream runs it anyway via build-specific lab scripts" 'upstream'
}

$checks | Format-Table -AutoSize -Wrap Status, Name, Owner, Detail
$fail = @($checks | Where-Object Status -eq 'FAIL').Count
$warn = @($checks | Where-Object Status -eq 'WARN').Count
"{0} passed, {1} failed, {2} warnings. Ready to attempt a boot: {3}" -f @($checks | Where-Object Status -eq 'PASS').Count, $fail, $warn, ($fail -eq 0)
if ($Report) { $checks | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $Report -Encoding utf8 }
if ($fail -gt 0) { exit 2 }
