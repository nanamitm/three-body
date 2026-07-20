<#
    このファイルは UTF-8 (BOM 付き) で保存すること。BOM がないと Windows PowerShell 5.1 が
    CP932 として読み、日本語コメントが化けて構文エラーになる。

.SYNOPSIS
    アプリアイコン (resources/app.ico) を生成する。

.DESCRIPTION
    8 の字解をモチーフに、Gerono のレムニスケート x = cos t, y = sin(2t)/2 の軌道と
    その上を回る 3 天体を描く。複数解像度を 1 つの ICO にまとめる
    （各画像は PNG として格納。Windows Vista 以降が対応する形式）。

.EXAMPLE
    pwsh tools/make_icon.ps1
#>
[CmdletBinding()]
param(
    [string]$OutPath = (Join-Path (Split-Path $PSScriptRoot -Parent) "resources\app.ico"),
    [string]$PreviewPath = ""
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$sizes = @(256, 128, 64, 48, 32, 16)

$background = [System.Drawing.Color]::FromArgb(255, 11, 13, 20)
$orbit      = [System.Drawing.Color]::FromArgb(255, 255, 217, 61)
$bodyColors = @(
    [System.Drawing.Color]::FromArgb(255, 255, 107, 107),
    [System.Drawing.Color]::FromArgb(255, 78, 205, 196),
    [System.Drawing.Color]::FromArgb(255, 255, 217, 61)
)

function New-IconBitmap([int]$size) {
    $bmp = New-Object System.Drawing.Bitmap $size, $size
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic

    # 背景（角丸の正方形）
    $radius = [double]$size * 0.22
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $radius * 2
    $path.AddArc(0, 0, $d, $d, 180, 90)
    $path.AddArc($size - $d, 0, $d, $d, 270, 90)
    $path.AddArc($size - $d, $size - $d, $d, $d, 0, 90)
    $path.AddArc(0, $size - $d, $d, $d, 90, 90)
    $path.CloseFigure()
    $brush = New-Object System.Drawing.SolidBrush $background
    $g.FillPath($brush, $path)
    $brush.Dispose()

    # 8 の字の軌道
    $cx = $size / 2.0
    $cy = $size / 2.0
    $ax = $size * 0.40
    $ay = $size * 0.38
    $points = New-Object System.Collections.Generic.List[System.Drawing.PointF]
    for ($i = 0; $i -le 240; $i++) {
        $t = 2.0 * [Math]::PI * $i / 240.0
        $x = $cx + $ax * [Math]::Cos($t)
        $y = $cy + $ay * [Math]::Sin(2.0 * $t) / 2.0
        $points.Add((New-Object System.Drawing.PointF $x, $y))
    }
    $penWidth = [Math]::Max(1.0, $size * 0.035)
    $pen = New-Object System.Drawing.Pen $orbit, $penWidth
    $pen.Color = [System.Drawing.Color]::FromArgb(150, $orbit)
    $pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    $g.DrawLines($pen, $points.ToArray())
    $pen.Dispose()

    # 軌道上の 3 天体（8 の字解と同じく等間隔に配置）
    $bodyRadius = [Math]::Max(1.5, $size * 0.095)
    for ($k = 0; $k -lt 3; $k++) {
        $t = 2.0 * [Math]::PI * $k / 3.0 + 0.5
        $x = $cx + $ax * [Math]::Cos($t)
        $y = $cy + $ay * [Math]::Sin(2.0 * $t) / 2.0

        # 小さいサイズではグローが潰れるので大きいときだけ描く
        if ($size -ge 48) {
            $glowRect = New-Object System.Drawing.RectangleF `
                ($x - $bodyRadius * 2.4), ($y - $bodyRadius * 2.4), ($bodyRadius * 4.8), ($bodyRadius * 4.8)
            $glowPath = New-Object System.Drawing.Drawing2D.GraphicsPath
            $glowPath.AddEllipse($glowRect)
            $glow = New-Object System.Drawing.Drawing2D.PathGradientBrush $glowPath
            $glow.CenterColor = [System.Drawing.Color]::FromArgb(120, $bodyColors[$k])
            $glow.SurroundColors = @([System.Drawing.Color]::FromArgb(0, $bodyColors[$k]))
            $g.FillEllipse($glow, $glowRect)
            $glow.Dispose()
            $glowPath.Dispose()
        }

        $b = New-Object System.Drawing.SolidBrush $bodyColors[$k]
        $g.FillEllipse($b, [float]($x - $bodyRadius), [float]($y - $bodyRadius),
                       [float]($bodyRadius * 2), [float]($bodyRadius * 2))
        $b.Dispose()
    }

    $g.Dispose()
    $path.Dispose()
    return $bmp
}

# 各サイズを PNG にして ICO を組み立てる
$pngs = @()
foreach ($s in $sizes) {
    $bmp = New-IconBitmap $s
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $pngs += , @{ Size = $s; Bytes = $ms.ToArray() }
    if ($PreviewPath -and $s -eq 256) { $bmp.Save($PreviewPath, [System.Drawing.Imaging.ImageFormat]::Png) }
    $ms.Dispose()
    $bmp.Dispose()
}

$dir = Split-Path $OutPath -Parent
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }

$fs = [System.IO.File]::Create($OutPath)
$bw = New-Object System.IO.BinaryWriter $fs
try {
    # ICONDIR
    $bw.Write([uint16]0)              # reserved
    $bw.Write([uint16]1)              # type = icon
    $bw.Write([uint16]$pngs.Count)

    # ICONDIRENTRY を並べたあとに画像本体が続く
    $offset = 6 + 16 * $pngs.Count
    foreach ($p in $pngs) {
        $dim = if ($p.Size -ge 256) { 0 } else { $p.Size }
        $bw.Write([byte]$dim)         # width
        $bw.Write([byte]$dim)         # height
        $bw.Write([byte]0)            # palette size
        $bw.Write([byte]0)            # reserved
        $bw.Write([uint16]1)          # color planes
        $bw.Write([uint16]32)         # bits per pixel
        $bw.Write([uint32]$p.Bytes.Length)
        $bw.Write([uint32]$offset)
        $offset += $p.Bytes.Length
    }
    foreach ($p in $pngs) { $bw.Write($p.Bytes) }
} finally {
    $bw.Dispose()
    $fs.Dispose()
}

Write-Output ("wrote {0} ({1} bytes, sizes: {2})" -f $OutPath, (Get-Item $OutPath).Length, ($sizes -join ", "))
