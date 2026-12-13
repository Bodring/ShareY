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
$src=New-Item -ItemType Directory -Path (Join-Path $here.FullName 'native')
$p=Start-Process -FilePath $bin -ArgumentList '--icon-test' -WindowStyle Hidden -PassThru -Wait -WorkingDirectory $src.FullName
if($p.ExitCode){throw "Native fixtures failed with $($p.ExitCode)"}
$frame=New-Item -ItemType Directory -Path (Join-Path $here.FullName 'frame')
$p=Start-Process -FilePath $bin -ArgumentList '--frame-test' -WindowStyle Hidden -PassThru -Wait -WorkingDirectory $frame.FullName
if($p.ExitCode){throw "Toolbar hover test failed with $($p.ExitCode)"}
Get-Content (Join-Path $frame.FullName "dim-test.log")
Write-Output "Toolbar hover and restored pixels OK"
$root=New-Item -ItemType Directory (Join-Path $here.FullName 'tray-test-profile/history') -Force
Add-Type -AssemblyName System.Drawing
$cache=New-Item -ItemType Directory -Path (Join-Path $here.FullName 'samples')
foreach($k in @(80,81,82,83,85,86,87,88,89)){
 $img=[System.Drawing.Bitmap]::FromFile("$src/native-$k.bmp")
 try{$img.Save("$cache/$k.png",[System.Drawing.Imaging.ImageFormat]::Png)}finally{$img.Dispose()}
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
