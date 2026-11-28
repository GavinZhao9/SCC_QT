<#
.SYNOPSIS
    Build SCC_QT.

.EXAMPLE
    .\build.ps1                 # Release, with GUI
    .\build.ps1 -Config Debug
    .\build.ps1 -NoGui          # core library + selftest only
    .\build.ps1 -Deploy         # also produce out\SCC-<ver>-win64.zip

.NOTES
    This file is intentionally ASCII-only so that Windows PowerShell 5.1
    can parse it regardless of the active code page.
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',

    [string]$QtDir = 'D:\Qt\6.8.3\msvc2022_64',

    [switch]$NoGui,

    [switch]$Deploy
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $root 'build'

# ---- locate MSVC ----
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found. Run build\install-msvc.ps1 as administrator first."
}
$vsPath = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath) | Select-Object -First 1
if (-not $vsPath) {
    throw "No Visual Studio installation with the C++ toolchain. Run build\install-msvc.ps1 first."
}
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $vcvars)) {
    throw "vcvars64.bat not found: $vcvars"
}
Write-Host "[1/3] MSVC: $vsPath" -ForegroundColor Cyan

if (-not (Test-Path $QtDir)) {
    throw "Qt directory not found: $QtDir (use -QtDir to override)"
}
$env:PATH = (Join-Path $QtDir 'bin') + ';' + $env:PATH
Write-Host "[1/3] Qt  : $QtDir" -ForegroundColor Cyan

# ---- assemble build batch ----
$guiFlag = if ($NoGui) { 'OFF' } else { 'ON' }
$cmakeArgs = "-S `"$root`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DSCC_BUILD_GUI=$guiFlag -DCMAKE_PREFIX_PATH=`"$QtDir`""
$buildArgs = "--build `"$buildDir`" --config $Config"

$batPath = Join-Path $buildDir '_build.bat'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$bat = @"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
echo [2/3] cmake configure
cmake $cmakeArgs
if errorlevel 1 exit /b 1
echo [3/3] cmake build
cmake $buildArgs
if errorlevel 1 exit /b 1
exit /b 0
"@
Set-Content -Path $batPath -Value $bat -Encoding ASCII

Write-Host "[2/3] configure + build ..." -ForegroundColor Cyan
& cmd /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) {
    throw "build failed, exit code $LASTEXITCODE"
}

# ---- selftest ----
$selftest = Join-Path $buildDir 'bin\scc_selftest.exe'
if (Test-Path $selftest) {
    Write-Host "[+] running core selftest ..." -ForegroundColor Cyan
    & $selftest
    if ($LASTEXITCODE -ne 0) {
        throw "core selftest failed (exit code $LASTEXITCODE)"
    }
}

# Packing is a separate step: run .\pack.ps1 after building.

