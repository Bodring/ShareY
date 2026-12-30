# Run against the native developer build. All files and marks are test fixtures.
$ErrorActionPreference='Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
$stamp=[Guid]::NewGuid().ToString('N').Substring(0,10)
$here=New-Item -ItemType Directory -Path "../../GalleryTest-$stamp"
$bin=Join-Path (Resolve-Path ..).Path "GalleryTest-$stamp.exe"
Write-Output $here.FullName
clang -DGALLERY_CHECK -std=c17 -O2 -s -Wall -Wextra -mwindows -municode tray.c tray.res.o -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o "$bin"
if($LASTEXITCODE){throw 'Gallery compile failed'}
# Standalone test images. Gallery tests do not run any icon experiments.
$root=New-Item -ItemType Directory (Join-Path $here.FullName 'tray-test-profile/history') -Force
Add-Type -AssemblyName System.Drawing
$cache=New-Item -ItemType Directory -Path (Join-Path $here.FullName 'samples')
foreach($k in @(80,81,82,83,85,86,87,88,89)){
 $shape=@(540,330,640,480,590,520,684,768,512,720)[$k-80]
 $img=[Drawing.Bitmap]::new($shape,392)
 $canvas=[Drawing.Graphics]::FromImage($img)
 $font=[Drawing.Font]::new('Segoe UI',24,[Drawing.FontStyle]::Bold)
 $pen=[Drawing.Pen]::new([Drawing.Color]::FromArgb(155,173,216,250),3)
 try{
    $canvas.SmoothingMode='AntiAlias'
    $canvas.Clear([Drawing.Color]::FromArgb(24+($k%4)*16,30+($k%5)*13,58+($k%7)*13))
    $canvas.DrawString("ShareY    $k",$font,[Drawing.Brushes]::White,26,19)
    for($j=0;$j -lt 12;$j++){
        $canvas.DrawBezier($pen,0,($j*20+140),($shape/3),($k%7*37),($shape*2/3),(415-$j*11),$shape,($j*20+96))
    }
    $img.Save((Join-Path $cache.FullName "$k.png"),[System.Drawing.Imaging.ImageFormat]::Png)
 }finally{$font.Dispose();$canvas.Dispose();$pen.Dispose();$img.Dispose()}
}
for($k=0;$k -lt 72;$k++){
 $date=[DateTime]::new(2021,1,11,15,30,0).AddMonths($k)
 $month=New-Item -ItemType Directory (Join-Path $root.FullName $date.ToString('yyyy-MM'))
 $count=if($k -eq 71){32}else{1+($k%4)}
 for($i=0;$i -lt $count;$i++){
  $app=if(!$i){'Firefox'}else{'ShareY'}
  $num=@(86,83,87,81,88,85,82,80,89)[$i%9]
  $target=Join-Path $month.FullName "$($app)_$($k)_$i.png"
  Copy-Item "$cache/$num.png" $target
  [IO.File]::SetLastWriteTime($target,$date.AddDays(-[Math]::Floor($i/8)).AddMinutes(-$i))
 }
}
$first=Join-Path $root.FullName '2021-01'
New-Item -ItemType File "$first/video.mp4","$first/motion.gif","$first/no.exe" | Out-Null
$p=Start-Process -FilePath $bin -ArgumentList '--self-test' -WindowStyle Hidden -PassThru -Wait -WorkingDirectory $here.FullName
Write-Output "exit $($p.ExitCode)"
Get-Content "$here/gallery.log"
if($p.ExitCode){throw "Gallery test failed with $($p.ExitCode)"}
} finally {
    if($bin -and (Test-Path -LiteralPath $bin)){
        Move-Item -LiteralPath $bin -Destination $here.FullName
    }
    Pop-Location
}
