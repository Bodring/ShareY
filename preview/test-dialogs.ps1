# Draw only on a private desktop, never the active user's desktop. All
# browser confirmation checks stop at DialogResult and cannot modify a key.
param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content "$Work/flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
if(!(Test-Path "$Work/framework-worker")){throw 'Use the compact ShareY 1.0.0 test build'}
$src="$Work/run/src"
$lab=(New-Item -ItemType Directory -Path "$Work/dialogs-$([guid]::NewGuid().ToString('N').Substring(0,8))").FullName
$engine=(New-Item -ItemType Directory -Path "$lab/run/engine" -Force).FullName
New-Item -ItemType Directory -Path "$lab/run/Fonts" -Force|Out-Null
Get-ChildItem -LiteralPath "$Work/run/Fonts" -Filter '*.ttf' -File | Copy-Item -Destination "$lab/run/Fonts"
foreach($lib in (Get-Content "$PSScriptRoot/framework/dependencies.json" -Raw|ConvertFrom-Json)){
    Copy-Item -LiteralPath "$Work/run/engine/$($lib.id).dll" -Destination $engine
}
Copy-Item -LiteralPath "$Work/run/engine/LiteCapture.exe.config" -Destination "$engine/HelperProbe.exe.config"
$compiler=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Roslyn\bincore\csc.dll"|Select-Object -Last 1
$refs=@(& "$PSScriptRoot/framework/fixture.ps1" -Source $src -Destination $engine)
$source=Get-Content -LiteralPath "$src/CaptureSeries.cs" -Raw
$a=$source.IndexOf('        string next=scrolling?CaptureText')
$b=$source.IndexOf('        using var dialog=ShareYPreview.Shell.WorkerDialog.Series(')
if($a -lt 0 -or $b -le $a){throw 'Missing staged capture text'}
$fixture=@'
internal static class Words {
    internal static (string next,string hint) Series(string lang,bool scrolling,bool retry){
        string CaptureText(string ru,string en,string de,string es,string fr,string zh)=>
            lang switch {"ru"=>ru,"de"=>de,"es"=>es,"fr"=>fr,"zh-CN"=>zh,_=>en};
'@
$fixture+=[Environment]::NewLine+$source.Substring($a,$b-$a)+'return (next,hint); } }'
Set-Content -LiteralPath "$lab/Words.cs" -Value $fixture -Encoding utf8

clang++ -Wall -Wextra -Werror -O2 -static -shared -o "$engine/HelperDesktop.dll" "$PSScriptRoot/WorkerDesktop.cpp" -luser32 -lole32
if($LASTEXITCODE){throw 'Cannot compile the desktop fixture'}
$shared='Typeface','InterfaceValues','InterfaceChrome','DesktopText','DesktopButton','DialogChrome','DialogScroll','WorkerDialogs','WorkerPalette'|ForEach-Object {"$src/$_.cs"}
dotnet $compiler.FullName /nologo /noconfig /nostdlib /target:exe /optimize+ /nowarn:0649 "/out:$engine/HelperProbe.exe" /define:PREVIEW_ENGINE @refs @shared "/resource:$src\InterfaceSpec.txt,ShareY.Interface" "/resource:$src\InterfaceDefault.txt,ShareY.InterfaceDefault" "$lab/Words.cs" "$PSScriptRoot/WorkerDialogTest.cs"
if($LASTEXITCODE){throw 'Cannot compile the dialog fixture'}
Write-Output "Snapshots $lab/screens"
foreach($mode in 'standard','stress'){
    $probe=Start-Process -FilePath "$engine/HelperProbe.exe" -ArgumentList $mode -WorkingDirectory $engine -WindowStyle Hidden -PassThru -Wait -RedirectStandardOutput "$lab/$mode.log" -RedirectStandardError "$lab/$mode.err"
    Get-Content -LiteralPath "$lab/$mode.log"
    if($probe.ExitCode -or !(Select-String -LiteralPath "$lab/$mode.log" -Pattern 'checks OK')){
        Get-Content -LiteralPath "$lab/$mode.err"
        throw "Dialog fixture failed ($mode)"
    }
}
