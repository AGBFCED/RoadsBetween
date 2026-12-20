# Generate the bundled, text-free controls in a staging directory.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$folder=New-Item -ItemType Directory -Force -Path "$PSScriptRoot\..\build\skin"
function New-Canvas([int]$w,[int]$h){
    $script:bmp=[Drawing.Bitmap]::new($w,$h)
    $script:g=[Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode='AntiAlias'
}
function Write-Control([string]$name){
    $bmp.Save((Join-Path $folder.FullName ($name+'.png')),[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bmp.Dispose()
}
function ConvertTo-Points([int[]]$p){
    for($i=0;$i -lt $p.Count;$i+=2){[Drawing.Point]::new($p[$i],$p[$i+1])}
}
function New-Ink([string]$rgb){[Drawing.ColorTranslator]::FromHtml('#'+$rgb)}
function Write-Polygon([string]$rgb,[int[]]$coords){
    $brush=[Drawing.SolidBrush]::new((New-Ink $rgb))
    $g.FillPolygon($brush,[Drawing.Point[]](ConvertTo-Points $coords))
    $brush.Dispose()
}
function Write-Stroke([string]$rgb,[float]$width,[int[]]$coords){
    $pen=[Drawing.Pen]::new((New-Ink $rgb),$width)
    $g.DrawLines($pen,[Drawing.Point[]](ConvertTo-Points $coords))
    $pen.Dispose()
}
foreach($name in 'Panel','Encounter'){
    New-Canvas 1400 210
    $accent='DDBE83';$edge='756648';$dark='0B1117';$light='1A2B33'
    if($name -eq 'Encounter'){$accent='F4B185';$edge='97603F';$dark='160E11';$light='442329'}
    $shape=[Drawing.Point[]](ConvertTo-Points @(4,23,23,4,1377,4,1396,23,1396,187,1377,206,23,206,4,187))
    $brush=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0,0),[Drawing.Point]::new(0,210),(New-Ink $light),(New-Ink $dark))
    $g.FillPolygon($brush,$shape)
    $brush.Dispose()
    $g.DrawPolygon([Drawing.Pen]::new((New-Ink $edge),2),$shape)
    foreach($x in 0,1400){foreach($y in 0,210){
        $g.ResetTransform()
        $g.TranslateTransform($x,$y)
        $g.ScaleTransform((1-2*$x/1400),(1-2*$y/210))
        Write-Stroke $accent 2 @(6,67,6,24,24,6,136,6)
        Write-Stroke $edge 2 @(14,48,14,30,30,14,86,14,95,6)
        Write-Polygon $accent @(16,16,32,8,23,23,8,32)
        Write-Polygon $dark @(17,17,25,13,20,20,13,25)
        Write-Polygon $accent @(129,6,139,2,149,6,139,10)
        Write-Stroke $edge 1 @(156,6,660,6,670,12,700,12)
    }}
    $g.ResetTransform()
    foreach($y in 8,202){
        Write-Polygon $accent @(688,$y,700,($y-6),712,$y,700,($y+6))
        Write-Polygon $dark @(694,$y,700,($y-3),706,$y,700,($y+3))
    }
    Write-Control $name
}
# Ivory chess pawn. Draw the silhouette first so all pieces share one outline.
New-Canvas 128 128
$pawn=[Drawing.Drawing2D.GraphicsPath]::new()
$pawn.AddArc(42,6,44,44,126,288)
$pawn.AddLine(77,46,82,47)
$pawn.AddArc(76,47,12,12,-90,180)
$pawn.AddLine(82,59,78,59)
$pawn.AddBezier(78,59,78,74,85,82,96,90)
$pawn.AddBezier(96,90,100,93,101,97,100,101)
$pawn.AddBezier(100,101,106,104,108,110,108,116)
$pawn.AddBezier(108,116,107,120,102,120,99,120)
$pawn.AddLine(99,120,29,120)
$pawn.AddBezier(29,120,26,120,21,120,20,116)
$pawn.AddBezier(20,116,20,110,22,104,28,101)
$pawn.AddBezier(28,101,27,97,28,93,32,90)
$pawn.AddBezier(32,90,43,82,50,74,50,59)
$pawn.AddLine(50,59,46,59)
$pawn.AddArc(40,47,12,12,90,180)
$pawn.AddLine(46,47,51,46)
$pawn.CloseFigure()
$outline=[Drawing.Pen]::new((New-Ink '10151B'),11)
$outline.LineJoin='Round'
$g.DrawPath($outline,$pawn)
$outline.Dispose()
$g.SetClip($pawn)
function Write-Ivory([int]$x,[int]$y,[int]$width,[int]$height){
    $shine=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new($x,0),[Drawing.Point]::new(($x+$width),0),(New-Ink 'FFF2D0'),(New-Ink 'FFEAC0'))
    $stops=[Drawing.Drawing2D.ColorBlend]::new(5)
    $stops.Colors=[Drawing.Color[]]@((New-Ink 'E6C384'),(New-Ink 'FFFFF6'),(New-Ink 'FFF6D9'),(New-Ink 'CEA66C'),(New-Ink 'FFECC1'))
    $stops.Positions=[single[]]@(0,.25,.56,.89,1)
    $shine.WrapMode=[Drawing.Drawing2D.WrapMode]::TileFlipX
    $shine.InterpolationColors=$stops
    $g.FillRectangle($shine,0,$y,128,$height)
    $shine.Dispose()
}
Write-Ivory 28 59 72 33
Write-Ivory 28 92 72 10
Write-Ivory 20 102 88 20
Write-Ivory 40 46 48 13
Write-Ivory 42 4 44 42
$head=[Drawing.Drawing2D.GraphicsPath]::new()
$head.AddEllipse(42,6,44,44)
$glow=[Drawing.Drawing2D.PathGradientBrush]::new($head)
$glow.CenterPoint=[Drawing.PointF]::new(56,18)
$glow.CenterColor=New-Ink 'FFFFFF'
$glow.SurroundColors=[Drawing.Color[]]@((New-Ink 'D1AE73'))
$glow.FocusScales=[Drawing.PointF]::new(.42,.42)
$g.FillEllipse($glow,42,6,44,44)
$glow.Dispose()
$head.Dispose()
Write-Stroke '916532' 3 @(43,47,85,47)
Write-Stroke '795127' 4 @(44,59,84,59)
Write-Stroke 'FFF9E0' 2 @(42,50,86,50)
Write-Stroke 'B5894F' 2 @(27,91,101,91)
Write-Stroke '80542A' 4 @(24,101,104,101)
Write-Stroke 'FFF9E0' 2 @(24,105,104,105)
Write-Stroke 'CA9D60' 3 @(18,118,110,118)
$g.ResetClip()
$pawn.Dispose()
Write-Control 'Traveller'
foreach($name in 'Stop','Progress'){
    New-Canvas 64 64
    Write-Polygon '10171C' @(0,32,32,0,64,32,32,64)
    Write-Polygon 'F8D696' @(6,32,32,6,58,32,32,58)
    Write-Polygon '233740' @(14,32,32,14,50,32,32,50)
    if($name -eq 'Progress'){Write-Polygon 'FFF5D8' @(22,32,32,9,42,32,32,55)}
    Write-Control $name
}
