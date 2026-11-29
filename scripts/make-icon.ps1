# Makes the launcher's icon, hub\ReadyPlayer2.Hub\Assets\portal.ico, from the portal sprite's own character map in
# hub\ReadyPlayer2.Hub\Arcade.cs (class PortalSprite, first frame), so the icon and the sprite never drift apart.
# Each size is a whole multiple of 16 and drawn square by square (no smoothing), stored as PNG inside the .ico (Windows
# Vista and later read that). Run again after changing the sprite, then rebuild the launcher.
#   scripts\make-icon.ps1 [-Preview <out.png>]   (-Preview also saves the 256 px picture to look at)
param([string]$Preview = "")
$repo = Split-Path -Parent $PSScriptRoot
$source = Join-Path $repo 'hub\ReadyPlayer2.Hub\Arcade.cs'
$out = Join-Path $repo 'hub\ReadyPlayer2.Hub\Assets\portal.ico'
Add-Type -AssemblyName System.Drawing

$text = Get-Content $source -Raw
$class = $text.Substring($text.IndexOf('class PortalSprite'))
$map = [regex]::Matches($class, '"([XOCWv*.]{16})"') | Select-Object -First 16 | ForEach-Object { $_.Groups[1].Value }
if ($map.Count -ne 16) { throw "found $($map.Count) map rows in PortalSprite, expected 16" }
function Colour([string]$name) {
    $m = [regex]::Match($class, "$name\s*=\s*new SolidColorBrush\(Color\.Parse\(`"#([0-9A-Fa-f]{6})`"\)\)")
    if (-not $m.Success) { throw "colour $name not found in PortalSprite" }
    [System.Drawing.ColorTranslator]::FromHtml('#' + $m.Groups[1].Value)
}
# First frame: C cyan, W white, sparks lit (as PortalSprite.Render draws frame 0, except sparks on rows where it blinks).
$colours = @{ 'X' = (Colour 'Outline'); 'O' = (Colour 'Purple'); 'C' = (Colour 'Cyan'); 'W' = (Colour 'White');
              'v' = (Colour 'Inside'); '*' = (Colour 'Spark') }

$pngs = @()
foreach ($size in 16, 32, 48, 64, 128, 256) {
    $cell = $size / 16
    $bmp = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear([System.Drawing.Color]::Transparent)
    for ($r = 0; $r -lt 16; $r++) { for ($c = 0; $c -lt 16; $c++) {
        $ch = [string]$map[$r][$c]
        if ($colours.ContainsKey($ch)) {
            $brush = New-Object System.Drawing.SolidBrush $colours[$ch]
            $g.FillRectangle($brush, $c * $cell, $r * $cell, $cell, $cell)
            $brush.Dispose()
        }
    } }
    $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    if ($Preview -and $size -eq 256) { $bmp.Save($Preview, [System.Drawing.Imaging.ImageFormat]::Png) }
    $bmp.Dispose()
    $pngs += , @($size, $ms.ToArray())
}

# ICO: a 6-byte header, a 16-byte entry per picture, then the pictures.
$fs = [System.IO.File]::Create($out)
$w = New-Object System.IO.BinaryWriter $fs
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$pngs.Count)
$offset = 6 + 16 * $pngs.Count
foreach ($p in $pngs) {
    $s = if ($p[0] -ge 256) { 0 } else { $p[0] }   # 0 means 256
    $w.Write([byte]$s); $w.Write([byte]$s); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$p[1].Length); $w.Write([uint32]$offset)
    $offset += $p[1].Length
}
foreach ($p in $pngs) { $w.Write($p[1]) }
$w.Close()
"Made $out ($((Get-Item $out).Length) bytes, sizes 16 to 256)"
