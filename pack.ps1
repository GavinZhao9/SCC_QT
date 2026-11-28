[CmdletBinding()]
param(
    [string]$QtDir = 'D:\Qt\6.8.3\msvc2022_64',
    [string]$DistName = 'SCC-2.0.0-win64'
)

# Portable package builder. Kept separate from build.ps1 so that packaging
# never interferes with compiling. ASCII-only on purpose.

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = $root + '\build\bin\SCC.exe'
$outDir = $root + '\out'
$distDir = $outDir + '\' + $DistName

if (-not (Test-Path $exe)) {
    throw "not found: $exe  (build first: .\build.ps1)"
}
$windeployqt = $QtDir + '\bin\windeployqt.exe'
if (-not (Test-Path $windeployqt)) {
    throw "windeployqt not found: $windeployqt"
}

Write-Host "[1/3] staging $distDir" -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
if (Test-Path $distDir) { Remove-Item $distDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $distDir | Out-Null
Copy-Item $exe $distDir -Force

Write-Host "[2/3] windeployqt" -ForegroundColor Cyan
# Run through a generated .bat and redirect everything inside cmd:
# PowerShell 5.1 turns any native stderr output into a terminating
# NativeCommandError under -ErrorAction Stop, so nothing may leak out.
$batPath = $root + '\build\_deploy.bat'
$wdLog = $root + '\build\windeployqt.log'
$batLines = @(
    '@echo off',
    ('"' + $windeployqt + '" --release --no-translations --no-system-d3d-compiler --no-opengl-sw "' + $distDir + '\SCC.exe" > "' + $wdLog + '" 2>&1'),
    'exit /b %errorlevel%'
)
Set-Content -Path $batPath -Value $batLines -Encoding ASCII
& cmd /c ('"' + $batPath + '"')
$deployCode = $LASTEXITCODE

if (-not (Test-Path ($distDir + '\Qt6Core.dll'))) {
    throw "windeployqt failed (exit $deployCode): Qt6Core.dll missing; see $wdLog"
}
if (-not (Test-Path ($distDir + '\platforms\qwindows.dll'))) {
    throw "windeployqt failed (exit $deployCode): platforms\qwindows.dll missing; see $wdLog"
}
Copy-Item ($root + '\README.md') $distDir -Force

Write-Host "[3/3] compressing" -ForegroundColor Cyan
$zip = $outDir + '\' + $DistName + '.zip'
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path ($distDir + '\*') -DestinationPath $zip -Force

$sizeMb = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "[+] package: $zip  ($sizeMb MB)" -ForegroundColor Green
