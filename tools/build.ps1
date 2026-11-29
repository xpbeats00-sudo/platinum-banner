<#
.SYNOPSIS
  Configure, build and (optionally) test the native runtime.
.DESCRIPTION
  Uses the project-local CMake + Ninja from .venvs\build and the installed
  Visual Studio 2022 MSVC toolchain. Nothing is installed system-wide.
.EXAMPLE
  .\tools\build.ps1 -Config RelWithDebInfo -Test
#>
param(
    [ValidateSet('Debug', 'RelWithDebInfo', 'Release')]
    [string]$Config = 'RelWithDebInfo',
    [switch]$Test
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$venv = Join-Path $root '.venvs\build\Scripts'
if (-not (Test-Path (Join-Path $venv 'cmake.exe'))) {
    Write-Host 'Creating build venv with cmake + ninja...'
    python -m venv (Join-Path $root '.venvs\build')
    & (Join-Path $venv 'python.exe') -m pip install --quiet --disable-pip-version-check cmake ninja
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ x64 toolset was not found.' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'

# Import the MSVC environment into this process.
cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
$env:PATH = "$venv;$env:PATH"

$build = Join-Path $root "build\$Config"
& cmake -S $root -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Test) {
    & ctest --test-dir $build --output-on-failure
    exit $LASTEXITCODE
}
