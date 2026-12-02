<#
.SYNOPSIS
  Writes a Tower record list that also places the characters of the plaza and the hangar areas.
.DESCRIPTION
  D1 Reimagined's hand list (ps4/fixtures/56578/mission/sensor-clients-city_tower_default1-squads.txt)
  gives a member count to the 15 squads of Tower North only (record group 0x8d3f1166), so the
  Gunsmith, the Cryptarch, the Postmaster, the Vanguard and the others never appear: every vendor
  and civilian is a squad the server has to place (upstream notes/tower.md and
  ps4-56578-tower-evening-2026-10-29.md).

  Upstream's generated world table (worlds/bundles.tsv, made from build 56578 by their
  d1-world-table.py) lists the records of the other two areas: bundle 0x80c7a31a (group 0x8cc31436,
  plaza and underwatch, 18 squads) and bundle 0x80c7a2ee (group 0x19d43443, hangar, 16 squads).
  This script appends those records to the hand list, giving each squad the same record upstream
  gave the Tower North squads (one member wanted in the first two variants, generation 2, no
  encounter). That record is upstream's diagnostic reconstruction, not the original servers'
  values: which variant of a vendor stands where is a guess.

  Nothing is written to the repository; -OutFile goes to the staging folder.
#>
param(
    [Parameter(Mandatory)][string]$Fixtures,
    [Parameter(Mandatory)][string]$OutFile,
    # bundle tag = record group, as in bundles.tsv
    [AllowEmptyCollection()][string[]]$Bundles = @('0x80c7a31a', '0x80c7a2ee')
)
$ErrorActionPreference = 'Stop'
$hand = Join-Path $Fixtures 'mission\sensor-clients-city_tower_default1-squads.txt'
$table = Join-Path $Fixtures 'worlds\bundles.tsv'
$lines = [System.Collections.Generic.List[string]]::new()
$squadTail = $null
$have = @{}
foreach ($l in Get-Content -LiteralPath $hand) {
    $lines.Add($l)
    if ($l -match '^(0x[0-9a-fA-F]+) (0x[0-9a-fA-F]+) (\d+) ') {
        $have["$($Matches[1].ToLower()) $([Convert]::ToInt32($Matches[2], 16)) $($Matches[3])"] = $true
        if (-not $squadTail -and $l -match '^0x8d3f1166 0x1 \d+ 1 1 (0x[0-9A-Fa-f]+ [0-9a-f]+)$') { $squadTail = $Matches[1] }
    }
}
if (-not $squadTail) { throw "No Tower North squad record was found in $hand (upstream's list changed?)" }
$added = 0; $squads = 0
foreach ($row in Get-Content -LiteralPath $table) {
    $f = $row -split "`t"
    if ($f.Count -lt 4 -or $Bundles -notcontains $f[0].ToLower()) { continue }
    $group = $f[1].ToLower()
    $lines.Add("# Platinum Banner: bundle $($f[0]) (group $group, bubble $($f[2])) from worlds/bundles.tsv; squads given upstream's Tower North record")
    foreach ($rec in ($f[3] -split ' ' | Where-Object { $_ })) {
        $p = $rec -split ':'
        if ($p.Count -ne 3 -or $p[2].Length -ne 2) { throw "Unexpected record '$rec' in $table" }
        $key = "$group $($p[0]) $($p[1])"
        if ($have[$key]) { continue }
        $have[$key] = $true
        $line = '{0} 0x{1:x} {2} {3} {4}' -f $group, [int]$p[0], $p[1], $p[2][0], $p[2][1]
        if ([int]$p[0] -eq 1) { $line += " $squadTail"; $squads++ }
        $lines.Add($line); $added++
    }
}
New-Item -ItemType Directory -Force (Split-Path $OutFile) | Out-Null
[IO.File]::WriteAllLines($OutFile, $lines)
"Tower list: $added records added ($squads squads) to upstream's $((Get-Content -LiteralPath $hand | Where-Object { $_ -notmatch '^#' }).Count); written to $OutFile"
