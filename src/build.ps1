param([switch]$TrayOnly,[switch]$RefreshLibraries,[string]$GnfDirectory)
if($GnfDirectory){$GnfDirectory=(Resolve-Path -LiteralPath $GnfDirectory).Path}
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
 if(!$TrayOnly){
   if($RefreshLibraries){& .\prepare.ps1}
   $captureLibraries=Get-Content "$PSScriptRoot\capture-libraries.txt"
   foreach($dependency in $captureLibraries + @('LiteCapture.exe','ShareX.ScreenCaptureLib.dll','ffmpeg.exe','sounds\CaptureSound.wav','sounds\ActionCompletedSound.wav')){
     if(!(Test-Path -LiteralPath "..\engine\$dependency")){throw "Missing bundled file $dependency. Restore the engine directory from the ShareY archive."}
   }
   & .\compile-engine.ps1
   foreach($pack in 'Classic','Mono','Pixelarticons','HackerNoon','Retro16','Optics'){
     $icons=if($pack -eq "Classic"){"IconSources\WindowsClassic"}else{"IconSources\$pack"}
     $process=Start-Process -WindowStyle Hidden -PassThru -Wait -FilePath '..\engine\LiteCapture.exe' -WorkingDirectory $PSScriptRoot -ArgumentList "--make-icons $icons ..\engine\$pack.syi"
     if($process.ExitCode -ne 0){throw "Icon compiler failed for $pack (exit $($process.ExitCode))"}
   }
 }
 clang++ -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -fno-exceptions -fno-rtti -shared -static -s ScreenCapture.cpp -luser32 -lgdi32 -o ..\engine\ScreenCapture.dll
 if($LASTEXITCODE){throw 'native screen capture failed'}
 clang++ -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -shared -static -s ImageExport.cpp -luser32 -lshlwapi -lwindowscodecs -lole32 -luuid -o ..\engine\ImageExport.dll
 if($LASTEXITCODE){throw 'native export module failed'}
 clang++ -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -municode -static -s GalleryWorker.cpp -luser32 -lgdi32 -lruntimeobject -lshcore -lshlwapi -lwindowscodecs -lole32 -luuid -o ..\engine\GalleryWorker.exe
 if($LASTEXITCODE){throw 'gallery worker failed'}
 clang++ -std=c++17 -O2 -Wall -Wextra -fno-exceptions -fno-rtti -shared -static -s '-Wl,--export-all-symbols' MarkPaint.cpp -lgdiplus -lgdi32 -luser32 -o ..\engine\MarkPaint.dll
 if($LASTEXITCODE){throw 'native annotation module failed'}
 clang++ -std=c++17 -O2 -Wall -Wextra -shared -static -s '-Wl,--export-all-symbols' MarkProject.cpp -lgdiplus -lole32 -o ..\engine\MarkProject.dll
 if($LASTEXITCODE){throw 'project module failed'}
 # GNF is embedded only. Never put the standalone font in the distribution.
 if($GnfDirectory){
   $source=Join-Path $GnfDirectory 'GNF.ttf'
   if((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne 'F4271EB1996D5009D3270562F7146D99137FBE61F6E24A89A32B57CE2B62D8EE'){throw 'Unexpected GNF file'}
   windres -DGNF_EMBED -I "$GnfDirectory" tray.rc -O coff -o tray.res.o
 }else{
   windres tray.rc -O coff -o tray.res.o
 }
 if($LASTEXITCODE){throw 'resource error'}
 clang -std=c17 -O2 -fstack-protector-strong -s -Wall -Wextra -mwindows -municode tray.c tray.res.o -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o ..\ShareY.exe
 if($LASTEXITCODE){throw 'compile error'}
 llvm-objdump -p ..\ShareY.exe | Select-String 'DLL Name'
} finally {Pop-Location}

