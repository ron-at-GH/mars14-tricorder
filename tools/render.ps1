# Renders the enclosure concept to docs/images (cropped PNGs).
# Usage (PowerShell, from the repo root):  .\tools\render.ps1
# Requires OpenSCAD (2021.01 or newer).

param(
    [string]$OpenScad = "C:\Program Files\OpenSCAD\openscad.exe"
)

$root = Split-Path -Parent $PSScriptRoot
$scad = Join-Path $root "hardware\enclosure\enclosure.scad"
$out  = Join-Path $root "docs\images"
$tmp  = Join-Path ([IO.Path]::GetTempPath()) "mars14-renders"
New-Item -ItemType Directory -Force $out, $tmp | Out-Null

# name = view (0 assembled / 1 exploded), image size, camera eye direction
$views = @(
    @{ n = "front";       v = 0; s = "1600,1100"; c = "20,-110,160,0,0,0" },
    @{ n = "back";        v = 0; s = "1600,1100"; c = "-40,-100,-150,0,0,0" },
    @{ n = "sensor-head"; v = 0; s = "1400,1100"; c = "130,-75,55,0,0,0" },
    @{ n = "exploded";    v = 1; s = "1800,1300"; c = "150,-130,110,0,0,0" }
)
$common = @("--preview", "--colorscheme=Tomorrow", "--projection=p", "--viewall", "--autocenter")

$jobs = foreach ($x in $views) {
    $argList = @("-D", "view=$($x.v)", "--imgsize=$($x.s)", "--camera=$($x.c)") + $common + @("-o", (Join-Path $tmp "$($x.n).png"), $scad)
    Start-Process $OpenScad -ArgumentList $argList -PassThru -WindowStyle Hidden
}
$jobs | Wait-Process

# Crop the light background, keep a small margin
Add-Type -AssemblyName System.Drawing
foreach ($x in $views) {
    $bmp = [System.Drawing.Bitmap]::FromFile((Join-Path $tmp "$($x.n).png"))
    $minx = $bmp.Width; $miny = $bmp.Height; $maxx = 0; $maxy = 0
    for ($y = 0; $y -lt $bmp.Height; $y += 2) {
        for ($i = 0; $i -lt $bmp.Width; $i += 2) {
            $c = $bmp.GetPixel($i, $y)
            if (($c.R + $c.G + $c.B) -lt 700) {
                if ($i -lt $minx) { $minx = $i }; if ($i -gt $maxx) { $maxx = $i }
                if ($y -lt $miny) { $miny = $y }; if ($y -gt $maxy) { $maxy = $y }
            }
        }
    }
    $p = 30
    $minx = [Math]::Max(0, $minx - $p); $miny = [Math]::Max(0, $miny - $p)
    $maxx = [Math]::Min($bmp.Width - 1, $maxx + $p); $maxy = [Math]::Min($bmp.Height - 1, $maxy + $p)
    $crop = $bmp.Clone((New-Object System.Drawing.Rectangle($minx, $miny, ($maxx - $minx), ($maxy - $miny))), $bmp.PixelFormat)
    $bmp.Dispose()
    $crop.Save((Join-Path $out "$($x.n).png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $crop.Dispose()
    Write-Output "$($x.n).png"
}
