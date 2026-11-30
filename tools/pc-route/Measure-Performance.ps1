<#
.SYNOPSIS
  A repeatable performance measurement: starts mission 1 (A Guardian Rises), presses through the
  title, and for -Seconds records the frame rate, the draw-path cost and the CPU time of each of
  the game process's threads. Nobody plays: it measures the opening (cinematics, then the Guardian
  standing at the start), the same scene every time, so two runs can be compared.
.DESCRIPTION
  Takes the keyboard focus while it presses Enter at the title. Output: gamedata\perf\<Name>\
  (threads.csv, summary.txt). The session is stopped at the end.
.EXAMPLE
  pwsh -File tools\pc-route\Measure-Performance.ps1 -Name base
  pwsh -File tools\pc-route\Measure-Performance.ps1 -Name yield -RuntimeExtra D1_GPU_WAIT_YIELD=1
#>
param(
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,40}$')][string]$Name,
    [int]$Seconds = 180,
    # Runtime options for this run; D1_FPS=0 (uncapped) and D1_DRAW_STATS=1 are always set first.
    [string[]]$RuntimeExtra = @(),
    # Restrict the game process to these logical processors (a mask such as 0xFFFF), set once the
    # process exists. 0 = leave it to Windows.
    [uint64]$Affinity = 0,
    [int]$BootTimeoutSeconds = 420
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$pwsh = Join-Path $root '.toolchains\pwsh-7.7.0\pwsh.exe'
$out = Join-Path $root "gamedata\perf\$Name"
New-Item -ItemType Directory -Force $out | Out-Null
Add-Type @'
using System; using System.Runtime.InteropServices;
namespace PbPerf { public static class T {
  [DllImport("kernel32.dll")] public static extern IntPtr OpenThread(uint access, bool inherit, uint id);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
  [DllImport("kernel32.dll")] static extern int GetThreadDescription(IntPtr h, out IntPtr text);
  [DllImport("kernel32.dll")] static extern IntPtr LocalFree(IntPtr p);
  public static string Name(uint id) {
    IntPtr h = OpenThread(0x0800, false, id); if (h == IntPtr.Zero) return "";
    IntPtr p; string s = ""; if (GetThreadDescription(h, out p) >= 0 && p != IntPtr.Zero) { s = Marshal.PtrToStringUni(p); LocalFree(p); }
    CloseHandle(h); return s; }
} }
'@
$session = "perf-$Name-" + (Get-Date).ToString('HHmmss')
$extra = @('D1_FPS=0', 'D1_DRAW_STATS=1') + $RuntimeExtra
$game = Start-Process $pwsh -WindowStyle Hidden -PassThru -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
    "`"$(Join-Path $PSScriptRoot 'Play-Destiny.ps1')`"", '-Session', 'guardian-rises', '-Name', $session, '-RuntimeExtra', ($extra -join ','))
$boot = Join-Path $root 'gamedata\d1r-workspace\cfw-staging\contained-boot'
# The runtime's live log; the run folder gets its copy (emulator.log) only when the session ends.
$liveLog = Join-Path $root 'build\shadps4\user\log\shad_log.txt'
function Get-RunFolder { Get-ChildItem -LiteralPath $boot -Directory -Filter "*-$session" -ErrorAction SilentlyContinue | Select-Object -First 1 }
function Stop-Run {
    $r = Get-RunFolder; if ($r) { New-Item -ItemType File -Path (Join-Path $r.FullName 'stop') -Force | Out-Null }
    [void]$game.WaitForExit(120000)
}
function Get-Median($a) { if (-not $a.Count) { return 'n/a' }; $s = @($a | Sort-Object); $s[[int][math]::Floor($s.Count / 2)] }
try {
    # Through the title: Enter is "cross" in the PC layout. Stop pressing once the mission has begun.
    $deadline = (Get-Date).AddSeconds($BootTimeoutSeconds); $inMission = $false
    while (-not $inMission) {
        if ((Get-Date) -gt $deadline -or $game.HasExited) { throw 'The mission did not start in time.' }
        Start-Sleep -Seconds 3
        $r = Get-RunFolder; if (-not $r) { continue }
        $emu = $liveLog; $hostLog = Join-Path $r.FullName 'activity-host.log'
        if ((Test-Path $hostLog) -and (Select-String -LiteralPath $hostLog -Pattern 'mission step 0 at' -Quiet)) { $inMission = $true; break }
        if ((Test-Path $emu) -and (Select-String -LiteralPath $emu -Pattern "Entering state 'bootflow:start'" -Quiet)) {
            & (Join-Path $PSScriptRoot 'Drive-D1.ps1') -Steps 'key:Return' | Out-Null
        }
    }
    $proc = Get-Process shadps4 -ErrorAction Stop | Select-Object -First 1
    if ($Affinity) { $proc.ProcessorAffinity = [IntPtr][int64]$Affinity }
    $smi = (Get-Command nvidia-smi -ErrorAction SilentlyContinue).Source; $gpuUse = @()
    $csv = Join-Path $out 'threads.csv'; 't,thread,name,cpu_percent' | Set-Content $csv
    $prev = @{}; $names = @{}; $t0 = Get-Date; $last = $t0; $samples = 0
    while (((Get-Date) - $t0).TotalSeconds -lt $Seconds -and -not $proc.HasExited) {
        Start-Sleep -Seconds 2
        if ($smi) { $u = (& $smi --query-gpu=utilization.gpu --format=csv,noheader,nounits 2>$null | Select-Object -First 1); if ($u -match '^\s*\d+') { $gpuUse += [int]$u } }
        $proc.Refresh(); $now = Get-Date; $dt = ($now - $last).TotalMilliseconds; $last = $now; $samples++
        foreach ($th in $proc.Threads) {
            try { $cpu = $th.TotalProcessorTime.TotalMilliseconds } catch { continue }
            if ($prev.ContainsKey($th.Id)) {
                $pct = [math]::Round(100 * ($cpu - $prev[$th.Id]) / $dt, 1)
                if ($pct -ge 2) {
                    if (-not $names.ContainsKey($th.Id)) { $names[$th.Id] = [PbPerf.T]::Name([uint32]$th.Id) }
                    ('{0},{1},{2},{3}' -f [int]($now - $t0).TotalSeconds, $th.Id, ($names[$th.Id] -replace ',', ';'), $pct) | Add-Content $csv
                }
            }
            $prev[$th.Id] = $cpu
        }
    }
    $lines = Get-Content -LiteralPath $liveLog
    $fps = @($lines | Select-String 'uncapped: (\d+) frames/s' | ForEach-Object { [int]$_.Matches[0].Groups[1].Value })
    $gpu = @($lines | Select-String 'GPU thread (\d+)% in calls' | ForEach-Object { [int]$_.Matches[0].Groups[1].Value })
    $draws = @($lines | Select-String 'stats: (\d+) draws/s' | ForEach-Object { [int]$_.Matches[0].Groups[1].Value })
    $rateLines = @($lines | Select-String 'D1_FPS' | ForEach-Object { ($_.Line -replace '^.*?D1_FPS', 'D1_FPS') } | Select-Object -Last 12)
    $rows = @(Import-Csv $csv)
    $top = $rows | Group-Object name | ForEach-Object {
        $ids = @($_.Group | Select-Object -ExpandProperty thread -Unique).Count
        [pscustomobject]@{ Name = $_.Name; Threads = $ids
            MeanPercentEach = [math]::Round((($_.Group | ForEach-Object { [double]$_.cpu_percent } | Measure-Object -Sum).Sum / [math]::Max(1, $samples)) / $ids, 1)
            PeakPercent = ($_.Group | ForEach-Object { [double]$_.cpu_percent } | Measure-Object -Maximum).Maximum }
    } | Sort-Object MeanPercentEach -Descending | Select-Object -First 16
    $summary = @(
        "run $session  options: $($extra -join ' ')  sampled $Seconds s",
        "frames/s (uncapped lines: $($fps.Count)): median $(Get-Median $fps), min $(($fps | Measure-Object -Minimum).Minimum), max $(($fps | Measure-Object -Maximum).Maximum)",
        "GPU thread % in calls: median $(Get-Median $gpu), max $(($gpu | Measure-Object -Maximum).Maximum); draws/s median $(Get-Median $draws)",
        "graphics card load %: median $(Get-Median $gpuUse), max $(($gpuUse | Measure-Object -Maximum).Maximum); affinity mask: $Affinity",
        'frame-rate lines:') + $rateLines + @('threads by CPU (percent of one core, mean over the run, per thread of that name):') + ($top | Format-Table -AutoSize | Out-String)
    $summary | Set-Content (Join-Path $out 'summary.txt'); $summary
} finally { Stop-Run }
