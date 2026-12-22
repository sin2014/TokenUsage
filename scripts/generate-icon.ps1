#requires -Version 7.0
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Split-Path -Parent $PSScriptRoot
$sizes = @(16, 20, 24, 32, 40, 48, 64, 128, 256)
$frames = [System.Collections.Generic.List[byte[]]]::new()
$family = [System.Drawing.FontFamily]::new('Consolas')
$background = [System.Drawing.SolidBrush]::new([System.Drawing.ColorTranslator]::FromHtml('#EEF0E9'))
$foreground = [System.Drawing.SolidBrush]::new([System.Drawing.ColorTranslator]::FromHtml('#30332F'))
try {
    foreach ($size in $sizes) {
        $pixels = $size * 4
        $bitmap = [System.Drawing.Bitmap]::new($pixels, $pixels)
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        $tile = [System.Drawing.Drawing2D.GraphicsPath]::new()
        $glyph = [System.Drawing.Drawing2D.GraphicsPath]::new()
        $matrix = [System.Drawing.Drawing2D.Matrix]::new()
        $output = [System.Drawing.Bitmap]::new($size, $size)
        $scaled = [System.Drawing.Graphics]::FromImage($output)
        $stream = [System.IO.MemoryStream]::new()
        try {
            $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
            $graphics.Clear([System.Drawing.Color]::Transparent)
            $inset = $pixels * 0.025
            $side = $pixels - $inset * 2
            $diameter = $pixels * 0.28
            $tile.AddArc($inset, $inset, $diameter, $diameter, 180, 90)
            $tile.AddArc($inset + $side - $diameter, $inset, $diameter, $diameter, 270, 90)
            $tile.AddArc($inset + $side - $diameter, $inset + $side - $diameter, $diameter, $diameter, 0, 90)
            $tile.AddArc($inset, $inset + $side - $diameter, $diameter, $diameter, 90, 90)
            $tile.CloseFigure()
            $graphics.FillPath($background, $tile)
            $glyph.AddString(([string][char]0x03A3 + '.'), $family,
                [int][System.Drawing.FontStyle]::Bold, 100,
                [System.Drawing.PointF]::new(0, 0), [System.Drawing.StringFormat]::GenericTypographic)
            $bounds = $glyph.GetBounds()
            $factor = [Math]::Min($pixels * 0.72 / $bounds.Width, $pixels * 0.60 / $bounds.Height)
            $matrix.Translate(-$bounds.X, -$bounds.Y, [System.Drawing.Drawing2D.MatrixOrder]::Append)
            $matrix.Scale($factor, $factor, [System.Drawing.Drawing2D.MatrixOrder]::Append)
            $matrix.Translate(($pixels - $bounds.Width * $factor) / 2,
                ($pixels - $bounds.Height * $factor) / 2, [System.Drawing.Drawing2D.MatrixOrder]::Append)
            $glyph.Transform($matrix)
            $graphics.FillPath($foreground, $glyph)
            $scaled.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $scaled.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $scaled.DrawImage($bitmap, 0, 0, $size, $size)
            $output.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
            $frames.Add($stream.ToArray())
            if ($size -eq 256) {
                $output.Save((Join-Path $root 'assets\application.png'), [System.Drawing.Imaging.ImageFormat]::Png)
            }
        }
        finally {
            $stream.Dispose()
            $scaled.Dispose()
            $output.Dispose()
            $matrix.Dispose()
            $glyph.Dispose()
            $tile.Dispose()
            $graphics.Dispose()
            $bitmap.Dispose()
        }
    }
    $file = [System.IO.File]::Create((Join-Path $root 'assets\application.ico'))
    $writer = [System.IO.BinaryWriter]::new($file)
    try {
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]$sizes.Count)
        $offset = 6 + 16 * $sizes.Count
        for ($index = 0; $index -lt $sizes.Count; ++$index) {
            $dimension = if ($sizes[$index] -eq 256) {
                0
            }
            else {
                $sizes[$index]
            }
            $writer.Write([byte]$dimension)
            $writer.Write([byte]$dimension)
            $writer.Write([byte]0)
            $writer.Write([byte]0)
            $writer.Write([uint16]1)
            $writer.Write([uint16]32)
            $writer.Write([uint32]$frames[$index].Length)
            $writer.Write([uint32]$offset)
            $offset += $frames[$index].Length
        }
        foreach ($frame in $frames) {
            $writer.Write($frame)
        }
    }
    finally {
        $writer.Dispose()
        $file.Dispose()
    }
}
finally {
    $foreground.Dispose()
    $background.Dispose()
    $family.Dispose()
}
