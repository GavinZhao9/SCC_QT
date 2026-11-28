[CmdletBinding()]
param(
    [string]$OutputPath = ''
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$root = Split-Path -Parent $PSScriptRoot
if (-not $OutputPath) {
    $OutputPath = Join-Path $root 'resources\nscc.ico'
}

$sizes = @(16, 20, 24, 32, 48, 64, 128, 256)
$frames = @()

function New-AppIconPng([int]$size) {
    $bitmap = New-Object System.Drawing.Bitmap($size, $size,
        [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $graphics.Clear([System.Drawing.Color]::Transparent)

        $radius = [single]($size * 0.235)
        $diameter = [single]($radius * 2.0)
        $path = New-Object System.Drawing.Drawing2D.GraphicsPath
        try {
            $path.AddArc(0, 0, $diameter, $diameter, 180, 90)
            $path.AddArc($size - $diameter, 0, $diameter, $diameter, 270, 90)
            $path.AddArc($size - $diameter, $size - $diameter, $diameter, $diameter, 0, 90)
            $path.AddArc(0, $size - $diameter, $diameter, $diameter, 90, 90)
            $path.CloseFigure()

            $background = New-Object System.Drawing.SolidBrush(
                [System.Drawing.Color]::FromArgb(255, 10, 132, 255))
            try {
                $graphics.FillPath($background, $path)
            } finally {
                $background.Dispose()
            }
        } finally {
            $path.Dispose()
        }

        $centerX = [single]($size / 2.0)
        $top = [single]($size * 0.30)
        $bottom = [single]($size * 0.70)
        $head = [single]($size * 0.12)
        $stroke = [single]([Math]::Max(1.35, $size * 0.085))
        $pen = New-Object System.Drawing.Pen(
            [System.Drawing.Color]::FromArgb(245, 255, 255, 255), $stroke)
        try {
            $pen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
            $pen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
            $graphics.DrawLine($pen, $centerX, $top, $centerX, $bottom)
            $graphics.DrawLine($pen, $centerX - $head, $top + $head, $centerX, $top)
            $graphics.DrawLine($pen, $centerX + $head, $top + $head, $centerX, $top)
            $graphics.DrawLine($pen, $centerX - $head, $bottom - $head, $centerX, $bottom)
            $graphics.DrawLine($pen, $centerX + $head, $bottom - $head, $centerX, $bottom)
        } finally {
            $pen.Dispose()
        }

        $stream = New-Object System.IO.MemoryStream
        try {
            $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
            return ,$stream.ToArray()
        } finally {
            $stream.Dispose()
        }
    } finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
}

foreach ($size in $sizes) {
    $frames += [pscustomobject]@{
        Size = $size
        Bytes = New-AppIconPng $size
    }
}

$directory = Split-Path -Parent $OutputPath
if (-not (Test-Path $directory)) {
    New-Item -ItemType Directory -Path $directory | Out-Null
}

$file = [System.IO.File]::Open($OutputPath, [System.IO.FileMode]::Create)
$writer = New-Object System.IO.BinaryWriter($file)
try {
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$frames.Count)

    $offset = 6 + (16 * $frames.Count)
    foreach ($frame in $frames) {
        $dimension = if ($frame.Size -eq 256) { 0 } else { $frame.Size }
        $writer.Write([byte]$dimension)
        $writer.Write([byte]$dimension)
        $writer.Write([byte]0)
        $writer.Write([byte]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]32)
        $writer.Write([uint32]$frame.Bytes.Length)
        $writer.Write([uint32]$offset)
        $offset += $frame.Bytes.Length
    }
    foreach ($frame in $frames) {
        $writer.Write($frame.Bytes)
    }
} finally {
    $writer.Dispose()
    $file.Dispose()
}

Write-Host "[icon] $OutputPath"
