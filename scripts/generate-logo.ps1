#Requires -Version 5.1
<#
.SYNOPSIS
    Generates OmniTube 5's original guitar-pick emblem (inspired by dark matte pick + angular crimson runic mark)
    as transparent 512x512 PNG and true multi-resolution Windows ICO (256, 128, 64, 48, 32, 16 px).
#>

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

Add-Type -AssemblyName System.Drawing

$repoRoot = Split-Path -Parent $PSScriptRoot
$assetsDir = Join-Path $repoRoot "assets"
New-Item -ItemType Directory -Force -Path $assetsDir | Out-Null

function New-PickBitmap {
    param([int]$Size)

    $bmp = New-Object System.Drawing.Bitmap($Size, $Size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.Clear([System.Drawing.Color]::Transparent)

    $s = [float]$Size

    # Classic ergonomic guitar pick contour (normalized 0..1)
    $pickPath = New-Object System.Drawing.Drawing2D.GraphicsPath
    $pTop   = [System.Drawing.PointF]::new(0.50 * $s, 0.06 * $s)
    $pRTop  = [System.Drawing.PointF]::new(0.91 * $s, 0.14 * $s)
    $pRMid  = [System.Drawing.PointF]::new(0.91 * $s, 0.42 * $s)
    $pTip   = [System.Drawing.PointF]::new(0.50 * $s, 0.94 * $s)
    $pLMid  = [System.Drawing.PointF]::new(0.09 * $s, 0.42 * $s)
    $pLTop  = [System.Drawing.PointF]::new(0.09 * $s, 0.14 * $s)

    $pickPath.AddBezier($pTop, [System.Drawing.PointF]::new(0.75 * $s, 0.06 * $s), $pRTop, [System.Drawing.PointF]::new(0.90 * $s, 0.28 * $s))
    $pickPath.AddBezier([System.Drawing.PointF]::new(0.90 * $s, 0.28 * $s), $pRMid, [System.Drawing.PointF]::new(0.76 * $s, 0.72 * $s), $pTip)
    $pickPath.AddBezier($pTip, [System.Drawing.PointF]::new(0.24 * $s, 0.72 * $s), $pLMid, [System.Drawing.PointF]::new(0.10 * $s, 0.28 * $s))
    $pickPath.AddBezier([System.Drawing.PointF]::new(0.10 * $s, 0.28 * $s), $pLTop, [System.Drawing.PointF]::new(0.25 * $s, 0.06 * $s), $pTop)
    $pickPath.CloseFigure()

    # Matte obsidian body with subtle studio lighting gradient
    $bodyBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        [System.Drawing.PointF]::new(0.15 * $s, 0.05 * $s),
        [System.Drawing.PointF]::new(0.85 * $s, 0.95 * $s),
        [System.Drawing.Color]::FromArgb(255, 34, 37, 39),
        [System.Drawing.Color]::FromArgb(255, 16, 17, 19)
    )
    $g.FillPath($bodyBrush, $pickPath)

    # Subtle inner forged shadow + machined slate-copper rim bevel
    $rimPenW = [Math]::Max(1.0, 0.024 * $s)
    $rimBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        [System.Drawing.PointF]::new(0.1 * $s, 0.05 * $s),
        [System.Drawing.PointF]::new(0.9 * $s, 0.95 * $s),
        [System.Drawing.Color]::FromArgb(230, 120, 126, 128),
        [System.Drawing.Color]::FromArgb(230, 193, 139, 89)
    )
    $rimPen = New-Object System.Drawing.Pen($rimBrush, [float]$rimPenW)
    $g.DrawPath($rimPen, $pickPath)

    # Original OmniTube 5 forged-crimson runic geometric mark (vertical spine + upper V-crest + lower diamond)
    $strokeW = [Math]::Max(1.8, 0.062 * $s)
    $emberBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        [System.Drawing.PointF]::new(0.50 * $s, 0.16 * $s),
        [System.Drawing.PointF]::new(0.50 * $s, 0.80 * $s),
        [System.Drawing.Color]::FromArgb(255, 224, 58, 46),
        [System.Drawing.Color]::FromArgb(255, 168, 24, 24)
    )

    $runePen = New-Object System.Drawing.Pen($emberBrush, [float]$strokeW)
    $runePen.StartCap = [System.Drawing.Drawing2D.LineCap]::Triangle
    $runePen.EndCap   = [System.Drawing.Drawing2D.LineCap]::Triangle
    $runePen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Miter

    # Subtle dark crimson glow behind mark for contrast on small icons
    if ($Size -ge 48) {
        $glowPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(55, 220, 45, 35), [float]($strokeW * 1.9))
        $glowPen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
        $glowPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
        $glowPen.EndCap   = [System.Drawing.Drawing2D.LineCap]::Round

        $g.DrawLine($glowPen, [float](0.50 * $s), [float](0.17 * $s), [float](0.50 * $s), [float](0.79 * $s))
        $g.DrawLines($glowPen, @(
            [System.Drawing.PointF]::new(0.37 * $s, 0.21 * $s),
            [System.Drawing.PointF]::new(0.31 * $s, 0.30 * $s),
            [System.Drawing.PointF]::new(0.50 * $s, 0.45 * $s),
            [System.Drawing.PointF]::new(0.69 * $s, 0.30 * $s),
            [System.Drawing.PointF]::new(0.63 * $s, 0.21 * $s)
        ))
        $g.DrawPolygon($glowPen, @(
            [System.Drawing.PointF]::new(0.50 * $s, 0.45 * $s),
            [System.Drawing.PointF]::new(0.69 * $s, 0.59 * $s),
            [System.Drawing.PointF]::new(0.50 * $s, 0.75 * $s),
            [System.Drawing.PointF]::new(0.31 * $s, 0.59 * $s)
        ))
        $glowPen.Dispose()
    }

    # Central vertical spine (sharp forged taper at top and bottom)
    $g.DrawLine($runePen, [float](0.50 * $s), [float](0.17 * $s), [float](0.50 * $s), [float](0.79 * $s))

    # Upper angular V-crest with inward-hooked tips
    $g.DrawLines($runePen, @(
        [System.Drawing.PointF]::new(0.38 * $s, 0.21 * $s),
        [System.Drawing.PointF]::new(0.31 * $s, 0.30 * $s),
        [System.Drawing.PointF]::new(0.50 * $s, 0.45 * $s),
        [System.Drawing.PointF]::new(0.69 * $s, 0.30 * $s),
        [System.Drawing.PointF]::new(0.62 * $s, 0.21 * $s)
    ))

    # Lower angular diamond (evoking both runic geometry and tube filament diamond)
    $g.DrawPolygon($runePen, @(
        [System.Drawing.PointF]::new(0.50 * $s, 0.45 * $s),
        [System.Drawing.PointF]::new(0.69 * $s, 0.59 * $s),
        [System.Drawing.PointF]::new(0.50 * $s, 0.74 * $s),
        [System.Drawing.PointF]::new(0.31 * $s, 0.59 * $s)
    ))

    # Crisp subtle forged-ember inner highlight on larger sizes
    if ($Size -ge 128) {
        $hiPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(115, 255, 160, 120), [float]([Math]::Max(1.0, 0.012 * $s)))
        $g.DrawLine($hiPen, [float](0.50 * $s), [float](0.20 * $s), [float](0.50 * $s), [float](0.75 * $s))
        $hiPen.Dispose()
    }

    $runePen.Dispose()
    $emberBrush.Dispose()
    $rimPen.Dispose()
    $rimBrush.Dispose()
    $bodyBrush.Dispose()
    $pickPath.Dispose()
    $g.Dispose()
    return $bmp
}

# 1. Save 512x512 master PNG
$masterPng = Join-Path $assetsDir "omnitube5_logo.png"
$bmp512 = New-PickBitmap -Size 512
$bmp512.Save($masterPng, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp512.Dispose()

# 2. Build true multi-resolution Windows ICO (PNG-encoded frames: 256, 128, 64, 48, 32, 16)
$sizes = @(256, 128, 64, 48, 32, 16)
$pngFrames = New-Object System.Collections.Generic.List[byte[]]
foreach ($sz in $sizes) {
    $b = New-PickBitmap -Size $sz
    $ms = New-Object System.IO.MemoryStream
    $b.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $pngFrames.Add($ms.ToArray())
    $ms.Dispose()
    $b.Dispose()
}

$icoPath = Join-Path $assetsDir "omnitube5.ico"
$fs = [System.IO.File]::Open($icoPath, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write)
$bw = New-Object System.IO.BinaryWriter($fs)

# ICONDIR header (6 bytes)
$bw.Write([uint16]0)             # Reserved
$bw.Write([uint16]1)             # Type = 1 (ICO)
$bw.Write([uint16]$sizes.Count)  # Image count

# Calculate initial data offset: 6 + 16 * N
$offset = 6 + (16 * $sizes.Count)
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $sz = $sizes[$i]
    $dimByte = if ($sz -ge 256) { [byte]0 } else { [byte]$sz }
    $frameLen = $pngFrames[$i].Length

    $bw.Write($dimByte)          # Width (0 = 256)
    $bw.Write($dimByte)          # Height (0 = 256)
    $bw.Write([byte]0)           # Color palette count
    $bw.Write([byte]0)           # Reserved
    $bw.Write([uint16]1)         # Color planes
    $bw.Write([uint16]32)        # Bits per pixel
    $bw.Write([uint32]$frameLen) # Image size in bytes
    $bw.Write([uint32]$offset)   # Offset in file
    $offset += $frameLen
}

for ($i = 0; $i -lt $sizes.Count; $i++) {
    $bw.Write($pngFrames[$i])
}

$bw.Flush()
$bw.Dispose()
$fs.Dispose()

Write-Host "[OK] Master PNG generado: $masterPng" -ForegroundColor Green
Write-Host "[OK] Icono Windows multi-resolucion generado: $icoPath ($($sizes -join ', ') px)" -ForegroundColor Green
exit 0
