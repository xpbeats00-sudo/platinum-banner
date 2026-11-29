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

& cmd /c "`"$(Join-Path $src 'd1\Build-D1ShadPS4.cmd')`" `"$src`" `"$out`""
exit $LASTEXITCODE
