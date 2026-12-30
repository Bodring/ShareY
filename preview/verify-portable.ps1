param([Parameter(Mandatory)][string]$Path,[string]$Work="$PSScriptRoot\..\..\work\sharey-four\release",[switch]$HashesOnly,[switch]$ColdTray)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Path).Path
$zip=Join-Path $root 'ShareY-1.0.0-win-x64.zip'
$hashes=Get-Content -LiteralPath "$root\SHA256.txt" -Encoding utf8
if((Get-FileHash -LiteralPath $zip).Hash -ne $hashes[0].Substring(0,64)){throw 'ZIP hash mismatch'}
# Windows must read all paths verbatim, including Cyrillic names, with
# either ZIP writer. Check membership before expanding into the fixture.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$members=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach($entry in $hashes[1..($hashes.Length-1)]){
 if($entry -notmatch '^[A-Fa-f0-9]{64}  portable/([^:]+)$'){throw 'Invalid relative hash entry'}
 $rel=$Matches[1]
 if([IO.Path]::IsPathRooted($rel) -or ($rel -split '[\\/]') -contains '..'){throw 'Invalid relative path'}
 if(!$members.Add("ShareY 1.0.0/$rel")){throw "Duplicate name $rel"}
}
$reader=[IO.Compression.ZipFile]::OpenRead($zip)
try{
 foreach($file in $reader.Entries){
  if(!$members.Remove($file.FullName)){throw "Unexpected ZIP entry $($file.FullName)"}
 }
 if($members.Count){throw 'Missing ZIP entries'}
}finally{$reader.Dispose()}
$test=Join-Path ($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Work)) ("unpacked-"+[Guid]::NewGuid().ToString('N').Substring(0,7))
New-Item -Path $test -ItemType Directory|Out-Null
Expand-Archive -LiteralPath $zip -DestinationPath $test
$folder=Join-Path $test 'ShareY 1.0.0'
$loose=Join-Path $root 'portable'
$checkLoose=Test-Path -LiteralPath $loose -PathType Container
foreach($entry in $hashes[1..($hashes.Length-1)]){
 $rel=$entry.Substring(66+'portable/'.Length)
 if($checkLoose -and (Get-FileHash -LiteralPath (Join-Path $loose $rel)).Hash -ne $entry.Substring(0,64)){throw "Unexpected portable hash $rel"}
 if((Get-FileHash -LiteralPath (Join-Path $folder $rel)).Hash -ne $entry.Substring(0,64)){throw "Unexpected hash after extraction $rel"}
}
Write-Output "Checked $($hashes.Length-1) files"
if($checkLoose){
 if((Get-ChildItem -LiteralPath $loose -File -Force -Recurse).Count -ne $hashes.Length-1 -or
    (Test-Path -LiteralPath "$loose/Data") -or (Test-Path -LiteralPath "$loose/Modules")){throw 'Portable folder is not clean'}
 Write-Output 'Portable folder and extracted archive have identical file hashes'
}
$exe=Join-Path $folder 'ShareY.exe'
if(Test-Path -LiteralPath "$folder\Data"){throw 'Profile already exists'}
$codec=(Get-FileHash -LiteralPath "$folder/engine/ffmpeg.exe").Hash
$approved=@(Get-Content -LiteralPath "$PSScriptRoot/encoder/approved.txt" | ForEach-Object {($_ -split ' ')[0]})
if($codec -notin $approved){throw 'Unknown FFmpeg binary'}
if($codec -eq $approved[0] -and !(Test-Path -LiteralPath "$folder/licenses/encoder/FFmpeg.txt" -PathType Leaf)){
 throw 'Missing media notices'
}
Write-Output "FFmpeg $codec"
if([Diagnostics.FileVersionInfo]::GetVersionInfo($exe).FileVersion -ne '1.0.0'){throw 'Wrong version'}
$compact=Test-Path -LiteralPath "$folder/engine/LiteCapture.exe.config" -PathType Leaf
$worker=if($compact){"$folder/engine/LiteCapture.exe"}else{"$folder/engine/LiteCapture.dll"}
$modules=@($exe,$worker,"$folder/ShareY.Core.dll") + @('ScreenCapture.dll','GalleryWorker.exe','MarkPaint.dll','MarkProject.dll','ShareY.Pdf.dll','ImageExport.dll' | ForEach-Object {Join-Path "$folder/engine" $_})
foreach($binary in $modules){
 if([Diagnostics.FileVersionInfo]::GetVersionInfo($binary).ProductVersion -cne '1.0.0'){throw "Wrong ProductVersion in $binary"}
}
$all=Get-ChildItem -LiteralPath $folder -Recurse -File
if(!(Test-Path -LiteralPath "$folder/engine/ShareY.Pdf.dll" -PathType Leaf) -or
   (!$compact -and !(Test-Path -LiteralPath "$folder/engine/WinRT.Runtime.dll" -PathType Leaf)) -or
   ($all|Where-Object {$_.Name -eq 'Microsoft.Windows.SDK.NET.dll'})){
 throw 'Unexpected PDF renderer or missing SkiaSharp dependency'
}
if($compact){
 if($all|Where-Object {$_.Name -in 'coreclr.dll','WinRT.Runtime.dll','System.Private.CoreLib.dll','LiteCapture.dll','LiteCapture.runtimeconfig.json'}){throw 'Mixed capture runtimes'}
 $meta=[Reflection.AssemblyName]::GetAssemblyName($worker)
 if($meta.Name -cne 'LiteCapture' -or !(Test-Path -LiteralPath "$folder/licenses/worker-MIT.txt" -PathType Leaf)){throw 'Incomplete capture worker'}
 Write-Output 'Framework 4.8 worker and shell'
}
if($all|Where-Object {$_.Name -match '^(Avalonia\.|av_libglesv2\.|ShareX\.|(?:lib)?HarfBuzzSharp\.|Vortice\.|SharpGen\.|MicroCom\.|Newtonsoft\.Json\.).*dll$'}){
 throw 'Legacy window capture libraries leaked into the portable archive'
}
if($all.Count -ne $hashes.Length-1 -or ($all|Where-Object {$_.Name -match 'webview|^app\.html$'})){throw 'Unexpected portable contents'}
$assembly=[Reflection.Assembly]::Load([IO.File]::ReadAllBytes($exe))
$deps=$assembly.GetReferencedAssemblies().Name
$resources=$assembly.GetManifestResourceNames()
if($all|Where-Object {$_.Name -match '^(LayoutStudio(\.Test)?\.exe|tool\.exe|module\.ini|sharey-dev\.py|verify-kit\.py|text-stats\.zip)$' -or $_.FullName -match '\\(Modules|developer-kit|developer)\\'}){throw 'Unexpected external tools'}
if(!($assembly.GetCustomAttributesData()|Where-Object {$_.AttributeType.Name -eq 'AssemblyMetadataAttribute' -and $_.ConstructorArguments[0].Value -eq 'ShareYLayout' -and $_.ConstructorArguments[1].Value -eq '2'})){throw 'Unknown layout schema'}
Write-Output 'Standalone host with layout schema 2, no developer kit or installed modules'
if(($deps -match 'WebView') -or ($resources -match 'html|webview') -or $resources -notcontains 'ShareY.Desktop'){throw 'Unexpected resources or references'}
Write-Output "References $deps"
Write-Output "Resources $resources"
# The review copy and the final release share Preview 4's single-instance
# lock. Never route an action to an instance opened by the user.
if($HashesOnly){Write-Output "Checked version and fresh archive. Launch skipped.";return}
[System.Threading.Mutex]$existing=$null
if([System.Threading.Mutex]::TryOpenExisting('Local\ShareY_Preview_104_SideBySide',[ref]$existing)){
    $existing.Dispose()
    Write-Output 'Verified extracted files and version. Another ShareY or Preview 4 instance is running. Launch skipped.'
    return
}
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class PreviewVerify {
    [DllImport("kernel32.dll")] public static extern ushort GetUserDefaultUILanguage();
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    private static extern IntPtr FindWindow(string name,string caption);
    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr window,out uint pid);
    [DllImport("user32.dll")]
    private static extern bool PostMessageW(IntPtr window,uint msg,IntPtr wp,IntPtr lp);
    public static IntPtr Tray(int started){
        var h=FindWindow("ShareY_Preview_4_Tray","ShareY");
        uint pid;
        if(h==IntPtr.Zero||GetWindowThreadProcessId(h,out pid)==0||pid!=started)return IntPtr.Zero;
        return h;
    }
    private delegate bool Visit(IntPtr h,IntPtr data);
    [DllImport("user32.dll")] private static extern bool EnumWindows(Visit visit,IntPtr tag);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetClassNameW(IntPtr h,System.Text.StringBuilder cls,int max);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetWindowTextW(IntPtr h,System.Text.StringBuilder text,int max);
    public static int CountForms(int started){
        int count=0;
        EnumWindows((h,_)=>{
            uint pid;
            if(GetWindowThreadProcessId(h,out pid)==0||pid!=started)return true;
            var cls=new System.Text.StringBuilder(160);GetClassNameW(h,cls,160);
            if(cls.ToString().StartsWith("WindowsForms10.")||cls.ToString()=="SXL_Main_2")count++;
            return true;
        },IntPtr.Zero);
        return count;
    }
    public static IntPtr MainUI(int started){
        IntPtr found=IntPtr.Zero;bool old=false;
        EnumWindows((h,_)=>{
            uint pid;
            if(GetWindowThreadProcessId(h,out pid)==0||pid!=started)return true;
            var cls=new System.Text.StringBuilder(160);GetClassNameW(h,cls,160);
            if(cls.ToString()=="SXL_Main_2")old=true;
            if(cls.ToString().StartsWith("WindowsForms10.")&&IsWindowVisible(h)){
                var title=new System.Text.StringBuilder(160);GetWindowTextW(h,title,160);
                if(title.ToString()=="ShareY")found=h;
            }
            return true;
        },IntPtr.Zero);
        if(old)throw new Exception("Legacy window exists");
        return found;
    }
    public static bool Hide(int started){
        var h=MainUI(started);
        return h!=IntPtr.Zero&&PostMessageW(h,0x112,(IntPtr)0xF060,IntPtr.Zero);
    }
    public static bool CloseTray(int started){
        var h=Tray(started);
        return h!=IntPtr.Zero&&PostMessageW(h,0x0010,IntPtr.Zero,IntPtr.Zero);
    }
}
"@
if($ColdTray){
 # Verify closing before the managed UI has ever received an event. Guard the
 # close by PID and window class in case the single-instance lock was taken.
 foreach($delay in 50,650){
  $cold=Start-Process -FilePath $exe -WorkingDirectory $folder -WindowStyle Hidden -ArgumentList '--tray' -PassThru
  try{
   $clock=[Diagnostics.Stopwatch]::StartNew()
   while([PreviewVerify]::Tray($cold.Id) -eq [IntPtr]::Zero -and !$cold.HasExited -and $clock.ElapsedMilliseconds -lt 10000){
    Start-Sleep -Milliseconds 30
   }
   if([PreviewVerify]::Tray($cold.Id) -eq [IntPtr]::Zero){throw 'Cold launch failed'}
   Start-Sleep -Milliseconds $delay
   if([PreviewVerify]::CountForms($cold.Id) -ne 0){throw 'Created a form before opening'}
   if($cold.Modules.ModuleName -match 'WebView'){throw 'Unexpected browser runtime'}
   Write-Output "Cold tray $delay ms. No visible or hidden WinForms windows."
  }finally{
   if(!$cold.HasExited -and [PreviewVerify]::CloseTray($cold.Id)){
    if(!$cold.WaitForExit(8000)){throw 'Cold shutdown timeout'}
   }
  }
  if(!$cold.HasExited -or $cold.ExitCode -ne 0){throw 'Cold shutdown failed'}
  if(Test-Path -LiteralPath "$folder\Data\window.txt"){throw 'Cold-only exit should not write window coordinates'}
 }
 Write-Output 'Both cold tray exits clean, no saved window'
}
$probe=Start-Process -FilePath $exe -WorkingDirectory $folder -WindowStyle Hidden -ArgumentList '--tray' -PassThru
try{
 $timer=[Diagnostics.Stopwatch]::StartNew()
 do{
  Start-Sleep -Milliseconds 100
  if($probe.HasExited){throw "The test copy exited ($($probe.ExitCode)). Is ShareY already running?"}
  $tray=[PreviewVerify]::Tray($probe.Id)
 }while($tray -eq [IntPtr]::Zero -and $timer.ElapsedMilliseconds -lt 10000)
 if($tray -eq [IntPtr]::Zero){throw "Did not find the test tray for PID $($probe.Id)"}
 Start-Sleep -Milliseconds 650
 $ini=Get-Content -LiteralPath "$folder\Data\settings.ini" -Encoding Unicode
 $target=Join-Path ([Environment]::GetFolderPath('MyPictures')) 'ShareY Preview 4'
 if(!(Test-Path -LiteralPath $target -PathType Container)){$target=Join-Path ([Environment]::GetFolderPath('MyPictures')) 'ShareY'}
 if($ini -notcontains "Folder=$target"){throw 'Unexpected output folder'}
 $windowsLanguage=[PreviewVerify]::GetUserDefaultUILanguage() -band 1023
 $expectedLanguage=switch($windowsLanguage){25{0} 7{2} 10{3} 12{4} 4{5} default{1}}
 $prefs=Get-ItemProperty -LiteralPath 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize' -ErrorAction SilentlyContinue
 $scheme=if($prefs.AppsUseLightTheme -in 0,1){$prefs.AppsUseLightTheme}elseif($prefs.SystemUsesLightTheme -in 0,1){$prefs.SystemUsesLightTheme}else{1}
 $side=if($scheme){1}else{2}
 foreach ($key in 'Keys=0','Cursor=0','Save=1','Copy=1','Format=2','Quality=92','FinishOnRelease=1','Theme=14','Mode=0',"PaletteSide=$side","LanguageId=$expectedLanguage",'FontIndex=11','HeadingFontIndex=11'){
  if($ini -notcontains $key){throw "Unexpected setting $key"}
 }
 if((Test-Path -LiteralPath "$folder\Data\Preview.log") -or (Test-Path -LiteralPath "$folder\Data\QA")){throw 'Boot error or QA data'}
 if($ColdTray -and [PreviewVerify]::CountForms($probe.Id) -ne 0){throw 'Window before first activation'}
 Write-Output "Fresh profile OK. Windows UI language $expectedLanguage, follow Windows, palette side $side, Inter, separate output folder, global keys off."
 # Use only the private test copy. Switch its destination before displaying a gallery.
 $fixture=New-Item -Type Directory -Path "$test\Empty"
 $ini.Replace("Folder=$target","Folder=$($fixture.FullName)")|Set-Content -LiteralPath "$folder\Data\settings.ini" -Encoding Unicode
 foreach($arg in @('--classic','--page=10','--arbitrary','--record','--settings','--gallery','--capture')){
    if([PreviewVerify]::Tray($probe.Id) -eq [IntPtr]::Zero){throw 'Lost the tested tray'}
    $activation=[Diagnostics.Stopwatch]::StartNew()
    $next=Start-Process -FilePath $exe -WorkingDirectory $folder -WindowStyle Hidden -ArgumentList $arg -PassThru
    if(!$next.WaitForExit(8000) -or $next.ExitCode -ne 0){throw "Duplicate did not exit $arg"}
    $timer.Restart()
    do {
       Start-Sleep -Milliseconds 80
       $ui=[PreviewVerify]::MainUI($probe.Id)
    }while($ui -eq [IntPtr]::Zero -and $timer.ElapsedMilliseconds -lt 5000)
    if($ui -eq [IntPtr]::Zero){throw "Missing M1 for $arg"}
    Write-Output "Activation $arg visible in $($activation.ElapsedMilliseconds) ms including duplicate start and polling"
    if($probe.Modules.ModuleName -match 'WebView'){throw "Browser module after $arg"}
    # Hide posts SC_CLOSE. On the first activation the form can be visible
    # before its UI thread has finished painting and consumed this message.
    $hideTimer=[Diagnostics.Stopwatch]::StartNew()
    if(![PreviewVerify]::Hide($probe.Id)){throw "Hide failed for $arg"}
    do {
       if($probe.HasExited){throw "Process exited while hiding $arg"}
       $visible=[PreviewVerify]::MainUI($probe.Id) -ne [IntPtr]::Zero
       if(!$visible){break}
       Start-Sleep -Milliseconds 20
    }while($hideTimer.ElapsedMilliseconds -lt 5000)
    $hideMs=$hideTimer.ElapsedMilliseconds
    if($visible){throw "M1 still visible after $hideMs ms for $arg"}
    # Keep the previous observation interval as a separate stability check.
    Start-Sleep -Milliseconds 420
    if($probe.HasExited -or [PreviewVerify]::Tray($probe.Id) -ne $tray){throw "Tray lost after $arg"}
    if([PreviewVerify]::MainUI($probe.Id) -ne [IntPtr]::Zero){throw "M1 reopened after $arg"}
    Write-Output "$arg -> same PID, one M1 window, returned to tray in $hideMs ms including polling"
 }
 if((Test-Path -LiteralPath "$folder\Data\Preview.log") -or (Test-Path -LiteralPath "$folder\Data\WebView2")){throw 'Unexpected data after repeated launches'}
}finally{
 if(!$probe.HasExited){
  if(![PreviewVerify]::CloseTray($probe.Id)){throw "Cannot close the exact test tray for PID $($probe.Id)"}
  if(!$probe.WaitForExit(10000)){throw "The test tray did not stop, PID $($probe.Id)"}
 }
}
if($probe.ExitCode -ne 0){throw "Exit $($probe.ExitCode)"}
Write-Output "Clean exit $($probe.ExitCode). Verified copy $folder"
