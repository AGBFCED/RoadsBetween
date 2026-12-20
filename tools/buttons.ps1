# Standalone, original high-contrast keycaps for maps without button exports.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$folder=New-Item -ItemType Directory -Force -Path "$PSScriptRoot\..\build\buttons"
function New-KeyShape([float]$width, [bool]$pad, [float]$inset) {
    $path=[Drawing.Drawing2D.GraphicsPath]::new()
    $d=10+$inset
    $w=$width-2*$d
    $h=144-2*$d
    if($pad){$path.AddEllipse($d,$d,$w,$h)}
    else{
        $r=24
        $path.AddArc($d,$d,$r,$r,180,90)
        $path.AddArc(($d+$w-$r),$d,$r,$r,270,90)
        $path.AddArc(($d+$w-$r),($d+$h-$r),$r,$r,0,90)
        $path.AddArc($d,($d+$h-$r),$r,$r,90,90)
        $path.CloseFigure()
    }
    return $path
}
function Write-KeyIcon([string]$id,[string]$glyph,[bool]$pad,[string]$accent){
    $w=if($glyph -eq 'Esc'){240}else{144}
    $bmp=[Drawing.Bitmap]::new($w,144)
    $canvas=[Drawing.Graphics]::FromImage($bmp)
    $canvas.SmoothingMode='AntiAlias'
    $ink=[Drawing.ColorTranslator]::FromHtml($accent)
    $outer=New-KeyShape $w $pad 0
    $inner=New-KeyShape $w $pad 6
    $dark=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(255,10,14,18))
    $ring=[Drawing.Pen]::new($ink,6)
    $canvas.TranslateTransform(0,4)
    $canvas.FillPath($dark,$outer)
    $canvas.ResetTransform()
    $canvas.FillPath($dark,$outer)
    $area=[Drawing.Rectangle]::new(0,0,$w,144)
    $fill=[Drawing.Drawing2D.LinearGradientBrush]::new($area,[Drawing.Color]::FromArgb(255,60,69,74),[Drawing.Color]::FromArgb(255,18,23,29),90.0)
    $canvas.FillPath($fill,$inner)
    $canvas.DrawPath($ring,$inner)
    $face=[Drawing.FontFamily]::new("Segoe UI")
    $type=[Drawing.Drawing2D.GraphicsPath]::new()
    $type.AddString($glyph,$face,1,100,[Drawing.PointF]::new(0,0),[Drawing.StringFormat]::GenericTypographic)
    $b=$type.GetBounds()
    $size=[Math]::Min(($w-62)/$b.Width,71/$b.Height)
    $matrix=[Drawing.Drawing2D.Matrix]::new($size,0,0,$size,($w*.5-($b.Left+$b.Width*.5)*$size),(70-($b.Top+$b.Height*.5)*$size))
    $type.Transform($matrix)
    $text=[Drawing.SolidBrush]::new($ink)
    $canvas.FillPath($text,$type)
    $bmp.Save((Join-Path $folder.FullName "$id.png"),[Drawing.Imaging.ImageFormat]::Png)
    foreach($obj in $canvas,$bmp,$dark,$ring,$inner,$outer,$fill,$type,$face,$matrix,$text){$obj.Dispose()}
}
foreach($key in 'E','R','Esc'){Write-KeyIcon "Key$key" $key $false '#F5EEDF'}
Write-KeyIcon 'PadA' 'A' $true '#A2E097'
Write-KeyIcon 'PadB' 'B' $true '#FF998B'
Write-KeyIcon 'PadX' 'X' $true '#93CDFF'
