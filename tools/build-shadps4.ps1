<#
.SYNOPSIS
  Build the D1 Reimagined shadPS4 fork (third_party/d1reimagined-shadps4) with
  the fork's own build script and this project's local toolchain.
.DESCRIPTION
  Uses clang-cl from .toolchains\ (official LLVM release, extracted locally),
  CMake + Ninja from .venvs\build, and the installed Visual Studio MSVC
  environment. Output: build\shadps4\shadPS4.exe. The fork's source tree is
  not modified. Discord RPC and the updater are disabled by the fork's script.
#>
param([switch]$NoPatches)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root 'third_party\d1reimagined-shadps4'
$out = Join-Path $root 'build\shadps4'
$llvm = Get-ChildItem (Join-Path $root '.toolchains') -Directory -Filter 'clang+llvm-*' | Select-Object -First 1
if (-not $llvm) { throw 'No LLVM toolchain under .toolchains\ (see docs/PC_ROUTE.md).' }
$venv = Join-Path $root '.venvs\build\Scripts'
if (-not (Test-Path (Join-Path $venv 'cmake.exe'))) { throw 'Run tools\build.ps1 once to create the build venv.' }

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ x64 toolset was not found.' }

$env:LLVM_BIN = Join-Path $llvm.FullName 'bin'
$env:VCVARS = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$env:NINJA_DIR = $venv
$env:PATH = "$venv;$env:PATH"   # cmake.exe

# Platinum Banner's own changes live as patch files (patches\shadps4\*.patch), applied to the
# submodule's working tree for the duration of the build and always reverted, so the pinned
# upstream checkout stays unmodified at rest. -NoPatches builds upstream's source as it is.
$patches = @()
if (-not $NoPatches) {
    $patches = @(Get-ChildItem (Join-Path $root 'patches\shadps4') -Filter '*.patch' -ErrorAction SilentlyContinue | Sort-Object Name)
}
if (@(git -C $src status --porcelain --untracked-files=no).Count) {
    throw "The submodule has local changes; refusing to build over them: $src"
}
$applied = @()
$code = 1
try {
    foreach ($p in $patches) {
        git -C $src apply --whitespace=nowarn $p.FullName
        if ($LASTEXITCODE) { throw "Patch does not apply: $($p.Name)" }
        $applied += $p
        Write-Host "applied $($p.Name)"
    }
    & cmd /c "`"$(Join-Path $src 'd1\Build-D1ShadPS4.cmd')`" `"$src`" `"$out`""
    $code = $LASTEXITCODE
} finally {
    [array]::Reverse($applied)
    foreach ($p in $applied) { git -C $src apply -R --whitespace=nowarn $p.FullName }
    if (@(git -C $src status --porcelain --untracked-files=no).Count) {
        Write-Warning "The submodule is not clean after reverting patches; inspect $src"
    }
}
if ($code -eq 0) {
    ($patches | ForEach-Object { $_.Name }) -join "`n" | Set-Content -LiteralPath (Join-Path $out 'applied-patches.txt') -Encoding ascii
}
exit $code
