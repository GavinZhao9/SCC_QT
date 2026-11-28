<#
.SYNOPSIS
    构建 SCC_QT。

.EXAMPLE
    .\build.ps1                 # Release，含界面
    .\build.ps1 -Config Debug
    .\build.ps1 -NoGui          # 只构建核心库与自测
    .\build.ps1 -Deploy         # 额外生成便携包 out\SCC-<ver>-win64.zip
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',

    [string]$QtDir = 'D:\Qt\6.12.1\msvc2022_64',

    [switch]$NoGui,

    [switch]$Deploy
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $root 'build'

# ---- 定位 MSVC ----
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    throw "找不到 vswhere.exe，请先以管理员身份运行 build\install-msvc.ps1 安装 Visual Studio Build Tools。"
}
$vsPath = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath) | Select-Object -First 1
if (-not $vsPath) {
    throw "未找到带 C++ 工具链的 Visual Studio 安装，请先运行 build\install-msvc.ps1。"
}
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $vcvars)) {
    throw "找不到 vcvars64.bat：$vcvars"
}
Write-Host "[1/3] MSVC: $vsPath" -ForegroundColor Cyan

if (-not (Test-Path $QtDir)) {
    throw "找不到 Qt 目录：$QtDir（可用 -QtDir 指定）"
}
Write-Host "[1/3] Qt  : $QtDir" -ForegroundColor Cyan

# ---- 组装 cmake/构建命令 ----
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

Write-Host "[2/3] 配置 + 编译 ..." -ForegroundColor Cyan
& cmd /c "`"$batPath`""
if ($LASTEXITCODE -ne 0) {
    throw "构建失败，退出码 $LASTEXITCODE"
}

# ---- 自测 ----
$selftest = Join-Path $buildDir 'bin\scc_selftest.exe'
if (Test-Path $selftest) {
    Write-Host "[+] 运行核心自测 ..." -ForegroundColor Cyan
    & $selftest
    if ($LASTEXITCODE -ne 0) {
        throw "核心自测失败（退出码 $LASTEXITCODE）"
    }
}

# ---- 打包 ----
if ($Deploy) {
    $exe = Join-Path $buildDir 'bin\SCC.exe'
    if (-not (Test-Path $exe)) { throw "找不到 SCC.exe，无法打包（是否用了 -NoGui？）" }

    $windeployqt = Join-Path $QtDir 'bin\windeployqt.exe'
    $outDir = Join-Path $root 'out'
    New-Item -ItemType Directory -Force -Path $outDir | Out-Null

    $distName = "SCC-2.0.0-win64"
    $distDir = Join-Path $outDir $distName
    if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $distDir | Out-Null
    Copy-Item $exe $distDir -Force

    Write-Host "[+] windeployqt ..." -ForegroundColor Cyan
    & $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $distDir 'SCC.exe')
    if ($LASTEXITCODE -ne 0) { throw "windeployqt 失败" }

    Copy-Item (Join-Path $root 'README.md') $distDir -Force
    $zip = Join-Path $outDir "$distName.zip"
    if (Test-Path $zip) { Remove-Item $zip -Force }
    Compress-Archive -Path (Join-Path $distDir '*') -DestinationPath $zip
    Write-Host "[+] 便携包：$zip" -ForegroundColor Green
}
