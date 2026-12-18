# G10.1: neutral loader icon (drawn here, no game artwork): a gold "N" on a dark blue rounded square.
param([string]$OutDir)
Add-Type -AssemblyName System.Drawing
foreach ($s in 16, 24, 32, 48, 64, 256) {
  $b = New-Object System.Drawing.Bitmap $s, $s
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.Clear([System.Drawing.Color]::Transparent)
  $r = [Math]::Max(2, [int]($s * 0.18)); $p = New-Object System.Drawing.Drawing2D.GraphicsPath
  $w = $s - 1; $d = 2 * $r
  $p.AddArc(0, 0, $d, $d, 180, 90); $p.AddArc($w - $d, 0, $d, $d, 270, 90); $p.AddArc($w - $d, $w - $d, $d, $d, 0, 90); $p.AddArc(0, $w - $d, $d, $d, 90, 90); $p.CloseFigure()
  $g.FillPath((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 24, 36, 62))), $p)
  if ($s -ge 32) { $g.DrawPath((New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 200, 160, 70)), ([float]($s / 32))), $p) }
  $f = New-Object System.Drawing.Font 'Georgia', ([float]($s * 0.62)), ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
  $sf = New-Object System.Drawing.StringFormat; $sf.Alignment = 'Center'; $sf.LineAlignment = 'Center'
  $g.DrawString('N', $f, (New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 232, 190, 90))), (New-Object System.Drawing.RectangleF 0, ([float]($s * 0.03)), $s, $s), $sf)
  $b.Save((Join-Path $OutDir "icon-$s.png"), [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $b.Dispose()
}
