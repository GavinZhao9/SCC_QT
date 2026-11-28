[CmdletBinding()]
param(
    [string]$QtDir = 'D:\Qt\6.8.3\msvc2022_64'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$outDir = Join-Path $root 'out'
$payloadName = 'NSCC-1.1.0-win64-single-payload'
$payloadDir = Join-Path $outDir $payloadName
$payloadZip = $payloadDir + '.zip'
$singleExe = Join-Path $outDir 'NSCC-串口监视工具.exe'
$buildDir = Join-Path $root 'build'
$manifestPath = Join-Path $buildDir 'singlefile-manifest.txt'
$resourcePath = Join-Path $buildDir 'singlefile-payload.rc'

Write-Host '[1/4] build and deploy runtime payload' -ForegroundColor Cyan
& (Join-Path $root 'build.ps1') -QtDir $QtDir
if ($LASTEXITCODE -ne 0) {
    throw "build failed with exit code $LASTEXITCODE"
}
& (Join-Path $root 'pack.ps1') -QtDir $QtDir -DistName $payloadName
if ($LASTEXITCODE -ne 0) {
    throw "payload deployment failed with exit code $LASTEXITCODE"
}

$appExe = Join-Path $payloadDir 'NSCC.exe'
if (-not (Test-Path $appExe)) {
    throw "deployed NSCC.exe not found: $appExe"
}

Write-Host '[2/4] generate embedded resource manifest' -ForegroundColor Cyan
$payloadHash = (Get-FileHash $payloadZip -Algorithm SHA256).Hash.Substring(0, 16).ToLowerInvariant()
$files = Get-ChildItem $payloadDir -Recurse -File | Sort-Object FullName
$manifestLines = @(
    'NSCC_SINGLE_FILE_V1',
    ('runtime|' + $payloadHash)
)
$resourceLines = New-Object System.Collections.Generic.List[string]
$index = 0
foreach ($file in $files) {
    $relative = $file.FullName.Substring($payloadDir.Length + 1).Replace('\', '/')
    $resourceName = 'FILE_' + $index
    $manifestLines += ($resourceName + '|' + $file.Length + '|' + $relative)
    $sourcePath = $file.FullName.Replace('\', '/')
    $resourceLines.Add($resourceName + ' RCDATA "' + $sourcePath + '"')
    $index++
}
$manifestResourcePath = $manifestPath.Replace('\', '/')
$resourceLines.Add('MANIFEST RCDATA "' + $manifestResourcePath + '"')

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllLines($manifestPath, $manifestLines, $utf8NoBom)
[System.IO.File]::WriteAllLines(
    $resourcePath,
    $resourceLines,
    [System.Text.Encoding]::ASCII
)

Write-Host '[3/4] compile single-file launcher' -ForegroundColor Cyan
& (Join-Path $root 'build.ps1') -QtDir $QtDir -SingleFileRc $resourcePath
if ($LASTEXITCODE -ne 0) {
    throw "single-file build failed with exit code $LASTEXITCODE"
}

$builtExe = Join-Path $buildDir 'bin\NSCC-OneFile.exe'
if (-not (Test-Path $builtExe)) {
    throw "single-file executable not found: $builtExe"
}
Copy-Item $builtExe $singleExe -Force

Write-Host '[4/4] clean temporary payload' -ForegroundColor Cyan
$outRoot = [System.IO.Path]::GetFullPath($outDir).TrimEnd('\') + '\'
$legacyExe = Join-Path $outDir 'NSCC-OneFile.exe'
$legacySccExe = Join-Path $outDir 'SCC-OneFile.exe'
foreach ($temporary in @($payloadDir, $payloadZip, $legacyExe, $legacySccExe)) {
    if (-not (Test-Path $temporary)) {
        continue
    }
    $resolved = [System.IO.Path]::GetFullPath($temporary)
    if (-not $resolved.StartsWith($outRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to remove path outside out directory: $resolved"
    }
    Remove-Item -LiteralPath $resolved -Recurse -Force
}

$sizeMb = [math]::Round((Get-Item $singleExe).Length / 1MB, 1)
$hash = (Get-FileHash $singleExe -Algorithm SHA256).Hash
Write-Host "[done] $singleExe ($sizeMb MB)" -ForegroundColor Green
Write-Host "[sha256] $hash" -ForegroundColor DarkGray
