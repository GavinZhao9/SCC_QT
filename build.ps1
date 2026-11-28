<#
.SYNOPSIS
    Build NSCC_QT.

.EXAMPLE
    .\build.ps1                 # Release, with GUI
    .\build.ps1 -Config Debug
    .\build.ps1 -NoGui          # core library + selftest only

.NOTES
    ASCII-only on purpose: Windows PowerShell 5.1 parses .ps1 as ANSI when
    there is no BOM, so non-ASCII comments would break the script.
    Packaging is a separate step: run .\pack.ps1 after building.
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',

    [string]$QtDir = 'D:\Qt\6.8.3\msvc2022_64',

    [switch]$NoGui,

    [string]$SingleFileRc = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = $root + '\build'

# ---- locate MSVC ----
# vswhere is not used: this machine has both VS 2022 (v143) and VS 2026 (v144),
# and vswhere misbehaves when called from a script. Probe known install roots
# and prefer 2022, because Qt 6.8.3 msvc2022_64 binaries are built with v143.
$roots = @(
    'C:\Program Files\Microsoft Visual Studio',
    'C:\Program Files (x86)\Microsoft Visual Studio',
    'D:\Program Files\Microsoft Visual Studio',
    'D:\Microsoft Visual Studio'
)
$candidates = @()
foreach ($rootDir in $roots) {
    if (-not (Test-Path $rootDir)) { continue }
    foreach ($year in @('2022', '18')) {
        foreach ($edition in @('BuildTools', 'Community', 'Professional', 'Enterprise')) {
            $candidates += (Join-Path $rootDir ($year + '\' + $edition + '\VC\Auxiliary\Build\vcvars64.bat'))
        }
    }
}
$existing = @($candidates | Where-Object { Test-Path $_ })
if ($existing.Count -eq 0) {
    throw "No VS 2022/2026 installation with the C++ toolchain. Run build\install-msvc.ps1 first."
}
$vcvars = ($existing | Where-Object { $_ -like '*\2022\*' } | Select-Object -First 1)
if (-not $vcvars) {
    $vcvars = $existing | Select-Object -First 1
}
Write-Host "[1/3] MSVC: $vcvars" -ForegroundColor Cyan

if (-not (Test-Path $QtDir)) {
    throw "Qt directory not found: $QtDir (use -QtDir to override)"
}
$env:PATH = (Join-Path $QtDir 'bin') + ';' + $env:PATH
Write-Host "[1/3] Qt  : $QtDir" -ForegroundColor Cyan

# ---- assemble build batch ----
$guiFlag = if ($NoGui) { 'OFF' } else { 'ON' }
$singleFileFlag = if ($SingleFileRc) { 'ON' } else { 'OFF' }
$singleFileRcArg = if ($SingleFileRc) {
    $resolved = [System.IO.Path]::GetFullPath($SingleFileRc).Replace('\', '/')
    " -DSCC_SINGLE_FILE_RC=`"$resolved`""
} else {
    ''
}
$cmakeArgs = "-S `"$root`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DSCC_BUILD_GUI=$guiFlag -DSCC_BUILD_SINGLE_FILE=$singleFileFlag$singleFileRcArg -DCMAKE_PREFIX_PATH=`"$QtDir`""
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

$uitest = Join-Path $buildDir 'bin\scc_uitest.exe'
if (Test-Path $uitest) {
    Write-Host "[+] running UI smoke test ..." -ForegroundColor Cyan
    $oldQtPlatform = $env:QT_QPA_PLATFORM
    $env:QT_QPA_PLATFORM = 'offscreen'
    & $uitest
    $uiCode = $LASTEXITCODE
    if ($oldQtPlatform) {
        $env:QT_QPA_PLATFORM = $oldQtPlatform
    } else {
        $env:QT_QPA_PLATFORM = $null
    }
    if ($uiCode -ne 0) {
        throw "UI smoke test failed (exit code $uiCode)"
    }
}

$mcpTest = Join-Path $root 'tools\test-mcp.ps1'
if (Test-Path $mcpTest) {
    Write-Host "[+] running MCP smoke test ..." -ForegroundColor Cyan
    & $mcpTest -Exe (Join-Path $buildDir 'bin\NSCC.exe')
    if ($LASTEXITCODE -ne 0) {
        throw "MCP smoke test failed (exit code $LASTEXITCODE)"
    }
}

Write-Host "[done] binaries in $buildDir\bin" -ForegroundColor Green
