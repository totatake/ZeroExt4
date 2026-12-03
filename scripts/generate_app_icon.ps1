param(
    [string]$OutPath = (Join-Path (Split-Path -Parent $PSScriptRoot) "gui\ZeroExt4.Gui\Assets\zeroext4.ico")
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

function New-RoundedRectPath {
    param(
        [float]$X,
        [float]$Y,
        [float]$W,
        [float]$H,
        [float]$Radius
    )
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $Radius * 2.0
    if ($d -le 0.1) {
        $path.AddRectangle((New-Object System.Drawing.RectangleF $X, $Y, $W, $H))
        return $path
    }
    $path.AddArc($X, $Y, $d, $d, 180, 90)
    $path.AddArc($X + $W - $d, $Y, $d, $d, 270, 90)
    $path.AddArc($X + $W - $d, $Y + $H - $d, $d, $d, 0, 90)
    $path.AddArc($X, $Y + $H - $d, $d, $d, 90, 90)
    $path.CloseFigure()
    return $path
}

function Render-IconPngBytes {
    param([int]$TargetSize)

    # Render at 4x (min 256) and high-quality downsample for razor-sharp edges at all icon sizes.
    $canvas = [Math]::Max(256, $TargetSize * 4)
    $bmp = New-Object System.Drawing.Bitmap $canvas, $canvas, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    try {
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        try {
            $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
            $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
            $g.Clear([System.Drawing.Color]::Transparent)

            $pad = $canvas * 0.06
            $box = $canvas - (2.0 * $pad)
            $radius = $box * 0.23
            $rect = New-Object System.Drawing.RectangleF $pad, $pad, $box, $box

            $squircle = New-RoundedRectPath -X $pad -Y $pad -W $box -H $box -Radius $radius
            try {
                # Rich diagonal gradient: deep slate-navy -> royal blue -> electric cyan
                $bgBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
                    (New-Object System.Drawing.PointF $pad, $pad),
                    (New-Object System.Drawing.PointF ($pad + $box), ($pad + $box)),
                    [System.Drawing.Color]::FromArgb(255, 15, 23, 42),
                    [System.Drawing.Color]::FromArgb(255, 29, 78, 216)
                )
                $cb = New-Object System.Drawing.Drawing2D.ColorBlend
                $cb.Colors = @(
                    [System.Drawing.Color]::FromArgb(255, 15, 23, 42),
                    [System.Drawing.Color]::FromArgb(255, 30, 64, 175),
                    [System.Drawing.Color]::FromArgb(255, 37, 99, 235),
                    [System.Drawing.Color]::FromArgb(255, 14, 165, 233)
                )
                $cb.Positions = @(0.0, 0.42, 0.78, 1.0)
                $bgBrush.InterpolationColors = $cb
                $g.FillPath($bgBrush, $squircle)
                $bgBrush.Dispose()

                # Top-left subtle specular sheen inside squircle
                $g.SetClip($squircle)
                $glowBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
                    (New-Object System.Drawing.PointF $pad, $pad),
                    (New-Object System.Drawing.PointF $pad, ($pad + $box * 0.55)),
                    [System.Drawing.Color]::FromArgb(64, 186, 230, 253),
                    [System.Drawing.Color]::FromArgb(0, 186, 230, 253)
                )
                $g.FillRectangle($glowBrush, $pad, $pad, $box, ($box * 0.55))
                $glowBrush.Dispose()

                # Diagonal translucent geometric facet
                $facetPts = @(
                    (New-Object System.Drawing.PointF ($pad + $box * 0.45), $pad),
                    (New-Object System.Drawing.PointF ($pad + $box), $pad),
                    (New-Object System.Drawing.PointF ($pad + $box), ($pad + $box * 0.65)),
                    (New-Object System.Drawing.PointF ($pad + $box * 0.72), ($pad + $box * 0.30))
                )
                $facetBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(24, 255, 255, 255))
                $g.FillPolygon($facetBrush, $facetPts)
                $facetBrush.Dispose()
                $g.ResetClip()

                # Outer crisp rim border (visible on both light and dark taskbars)
                $rimWidth = [Math]::Max(2.0, $canvas * 0.028)
                $rimPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(180, 125, 211, 252), $rimWidth)
                $g.DrawPath($rimPen, $squircle)
                $rimPen.Dispose()
            }
            finally {
                $squircle.Dispose()
            }

            # Glowing bottom storage/speed bar
            $barW = $box * 0.56
            $barH = [Math]::Max(6.0, $box * 0.095)
            $barX = $pad + ($box - $barW) * 0.5
            $barY = $pad + $box * 0.755
            $barPath = New-RoundedRectPath -X $barX -Y $barY -W $barW -H $barH -Radius ($barH * 0.5)
            try {
                $barBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
                    (New-Object System.Drawing.PointF $barX, $barY),
                    (New-Object System.Drawing.PointF ($barX + $barW), $barY),
                    [System.Drawing.Color]::FromArgb(255, 56, 189, 248),
                    [System.Drawing.Color]::FromArgb(255, 52, 211, 153)
                )
                $g.FillPath($barBrush, $barPath)
                $barBrush.Dispose()
            }
            finally {
                $barPath.Dispose()
            }

            # Crisp vector "ZE" monogram slightly above center so the bottom speed bar balances it
            $fontSize = if ($TargetSize -le 20) { $canvas * 0.43 } else { $canvas * 0.40 }
            $font = New-Object System.Drawing.Font("Segoe UI", $fontSize, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
            $sf = New-Object System.Drawing.StringFormat
            $sf.Alignment = [System.Drawing.StringAlignment]::Center
            $sf.LineAlignment = [System.Drawing.StringAlignment]::Center
            $textRect = New-Object System.Drawing.RectangleF $pad, ($pad + $box * 0.05), $box, ($box * 0.72)

            $shadowBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(90, 2, 6, 23))
            $shadowRect = New-Object System.Drawing.RectangleF $textRect.X, ($textRect.Y + $canvas * 0.018), $textRect.Width, $textRect.Height
            $g.DrawString("ZE", $font, $shadowBrush, $shadowRect, $sf)
            $shadowBrush.Dispose()

            $textBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::White)
            $g.DrawString("ZE", $font, $textBrush, $textRect, $sf)
            $textBrush.Dispose()
            $sf.Dispose()
            $font.Dispose()
        }
        finally {
            $g.Dispose()
        }

        if ($canvas -eq $TargetSize) {
            $ms = New-Object System.IO.MemoryStream
            $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
            return ,$ms.ToArray()
        }

        $scaled = New-Object System.Drawing.Bitmap $TargetSize, $TargetSize, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
        try {
            $gs = [System.Drawing.Graphics]::FromImage($scaled)
            try {
                $gs.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
                $gs.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $gs.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $gs.DrawImage($bmp, 0, 0, $TargetSize, $TargetSize)
            }
            finally {
                $gs.Dispose()
            }
            $ms = New-Object System.IO.MemoryStream
            $scaled.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
            return ,$ms.ToArray()
        }
        finally {
            $scaled.Dispose()
        }
    }
    finally {
        $bmp.Dispose()
    }
}

$sizes = @(16, 24, 32, 48, 64, 256)
$frames = @()
foreach ($sz in $sizes) {
    $frames += ,@($sz, (Render-IconPngBytes -TargetSize $sz))
}

$outDir = Split-Path -Parent $OutPath
if (-not (Test-Path $outDir)) {
    New-Item -ItemType Directory -Path $outDir -Force | Out-Null
}

$fs = [System.IO.File]::Create($OutPath)
$bw = New-Object System.IO.BinaryWriter $fs
try {
    # ICONDIR header: reserved=0 (2B), type=1 icon (2B), count (2B)
    $bw.Write([uint16]0)
    $bw.Write([uint16]1)
    $bw.Write([uint16]$frames.Count)

    $offset = 6 + (16 * $frames.Count)
    foreach ($frame in $frames) {
        $sz = [int]$frame[0]
        $bytes = [byte[]]$frame[1]
        $dimByte = if ($sz -ge 256) { [byte]0 } else { [byte]$sz }
        $bw.Write($dimByte)            # bWidth
        $bw.Write($dimByte)            # bHeight
        $bw.Write([byte]0)             # bColorCount
        $bw.Write([byte]0)             # bReserved
        $bw.Write([uint16]1)           # wPlanes
        $bw.Write([uint16]32)          # wBitCount
        $bw.Write([uint32]$bytes.Length) # dwBytesInRes
        $bw.Write([uint32]$offset)     # dwImageOffset
        $offset += $bytes.Length
    }

    foreach ($frame in $frames) {
        $bytes = [byte[]]$frame[1]
        $bw.Write($bytes)
    }
}
finally {
    $bw.Dispose()
    $fs.Dispose()
}

Write-Host "Generated multi-resolution icon at $OutPath ($(($sizes -join ', ')) px)"
