param([switch]$TrayOnly,[switch]$RefreshLibraries,[string]$GnfDirectory)
if($GnfDirectory){$GnfDirectory=(Resolve-Path -LiteralPath $GnfDirectory).Path}
$ErrorActionPreference='Stop'
# The staged desktop build supplies the product identity in tray.rc.
# Copy only VERSIONINFO, without the executable's icons or other resources.
function New-ShareYVersionObject([string]$Name,[string]$Description) {
 if(!(Test-Path -LiteralPath "$PSScriptRoot/preview.rc")){return}
 $source=Get-Content -LiteralPath "$PSScriptRoot/tray.rc" -Raw -Encoding utf8
 $rc=$source.Substring($source.IndexOf('1 VERSIONINFO'))
 $module=[IO.Path]::GetFileNameWithoutExtension($Name)
 $rc=$rc.Replace('"FileDescription", "ShareY\0"',('"FileDescription", "ShareY '+$Description+'\0"'))
 $rc=$rc.Replace('"InternalName", "ShareY\0"',('"InternalName", "'+$module+'\0"'))
 $rc=$rc.Replace('"OriginalFilename", "ShareY.exe\0"',('"OriginalFilename", "'+$Name+'\0"'))
 if($Name.EndsWith('.dll')){$rc=$rc.Replace('FILETYPE 0x1L','FILETYPE 0x2L')}
 $rc | Set-Content -LiteralPath "$module.version.rc" -Encoding ascii
 windres "$module.version.rc" -O coff -o "$module.version.o" | Out-Host
 if($LASTEXITCODE){throw "Version resource failed for $Name"}
 return "$module.version.o"
}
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
 $screenVersion=@(New-ShareYVersionObject 'ScreenCapture.dll' 'Screen Capture')
 $imageVersion=@(New-ShareYVersionObject 'ImageExport.dll' 'Image Export')
 $pdfVersion=@(New-ShareYVersionObject 'ShareY.Pdf.dll' 'PDF Renderer')
 $galleryVersion=@(New-ShareYVersionObject 'GalleryWorker.exe' 'Gallery Worker')
 $paintVersion=@(New-ShareYVersionObject 'MarkPaint.dll' 'Annotation Renderer')
 $projectVersion=@(New-ShareYVersionObject 'MarkProject.dll' 'Project Codec')
 clang++ -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -fno-exceptions -fno-rtti -shared -static -s @screenVersion ScreenCapture.cpp -luser32 -lgdi32 -o ..\engine\ScreenCapture.dll
 if($LASTEXITCODE){throw 'native screen capture failed'}
 clang++ -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -shared -static -s @imageVersion ImageExport.cpp -luser32 -lshlwapi -lwindowscodecs -lole32 -luuid -o ..\engine\ImageExport.dll
 if($LASTEXITCODE){throw 'native export module failed'}
 & "$PSScriptRoot/build-gallery.ps1" -VersionResource $galleryVersion
 clang++ -std=c++17 -O2 -Wall -Wextra -fno-exceptions -fno-rtti -shared -static -s '-Wl,--export-all-symbols' @paintVersion MarkPaint.cpp -lgdiplus -lgdi32 -luser32 -o ..\engine\MarkPaint.dll
 if($LASTEXITCODE){throw 'native annotation module failed'}
 clang++ -std=c++17 -O2 -Wall -Wextra -shared -static -s '-Wl,--export-all-symbols' @projectVersion MarkProject.cpp -lgdiplus -lole32 -lwindowscodecs -luuid -o ..\engine\MarkProject.dll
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

