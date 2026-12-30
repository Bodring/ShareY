# Standalone recording regression. Keep one compact run for diagnosis.
# Example: ./src/tests/recording.ps1 -Folder ../work/movie -Engine ./engine
param([Parameter(Mandatory)][string]$Folder,[string]$Engine)
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
if(!$Engine){$Engine=Join-Path (Split-Path -Parent $src) 'engine'}
$Engine=(Resolve-Path -LiteralPath $Engine).Path
$encoder=(Resolve-Path -LiteralPath "$Engine\ffmpeg.exe").Path
if(Test-Path -LiteralPath $Folder){
    if(Get-ChildItem -LiteralPath $Folder -Force){throw "Use an empty directory. Previous results kept in $Folder"}
}else{New-Item -ItemType Directory -Path $Folder|Out-Null}
$Folder=(Resolve-Path -LiteralPath $Folder).Path
$libs='-luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32'.Split(' ')
Push-Location $src
try {
    windres tray.rc -O coff -o "$Folder\tray.res.o"
    if($LASTEXITCODE){throw 'Resources failed'}
    foreach($pair in @(@('test_record.c','basic'),@('tests\movie.c','movie'))){
        clang -std=c17 -O2 -s -Wall -Wextra -Werror -municode $pair[0] "$Folder\tray.res.o" @libs -o "$Folder\$($pair[1]).exe"
        if($LASTEXITCODE){throw "Compilation failed for $($pair[0])"}
    }
}finally{Pop-Location}
Push-Location $Folder
try{
    Copy-Item -LiteralPath $encoder -Destination "$Folder\ffmpeg.exe" -ErrorAction Stop
    $runner='"'+(Join-Path $Engine 'LiteCapture.exe')+'"'
    $checks=foreach($id in 'basic',0,1,2,3,4){
        $name=if($id -eq 'basic'){'basic'}else{"audio$id"}
        $run=New-Item -ItemType Directory -Path (Join-Path $Folder $name)
        $cmd=if($id -eq 'basic'){'basic.exe'}else{'movie.exe'}
        $seconds=if($id -eq 4){2}else{30}
        $line=if($id -eq 'basic'){$runner}else{"$runner $id $seconds"}
        $p=Start-Process -FilePath "$Folder\$cmd" -WindowStyle Hidden -PassThru -WorkingDirectory $run.FullName -ArgumentList $line -RedirectStandardOutput "$run\run.log" -RedirectStandardError "$run\error.log"
        [PSCustomObject]@{Process=$p;Run=$run}
    }
    $failed=$false
    foreach($check in $checks){
        $check.Process.WaitForExit()
        Get-Content "$($check.Run)\run.log","$($check.Run)\error.log"
        if($check.Process.ExitCode){$failed=$true}
    }
    if($failed){throw "Synthetic recording failed. See $Folder"}
    $sdk=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Roslyn\bincore\csc.dll"|Select-Object -Last 1
    $refs=Get-ChildItem "$env:ProgramFiles\dotnet\packs\Microsoft.NETCore.App.Ref\10.*\ref\net10.0\*.dll","$env:ProgramFiles\dotnet\packs\Microsoft.WindowsDesktop.App.Ref\10.*\ref\net10.0\*.dll"|Sort-Object Name -Unique|ForEach-Object {"/r:$($_.FullName)"}
    dotnet $sdk.FullName /nologo /target:exe /noconfig /nostdlib /optimize+ /main:MovieChecks /out:MovieChecks.dll @refs "$src\MovieTools.cs" "$PSScriptRoot\MovieChecks.cs"
    if($LASTEXITCODE){throw 'Movie tools compilation failed'}
    [IO.File]::WriteAllText("$Folder\MovieChecks.runtimeconfig.json",'{"runtimeOptions":{"tfm":"net10.0","framework":{"name":"Microsoft.WindowsDesktop.App","version":"10.0.0"}}}')
    dotnet .\MovieChecks.dll
    if($LASTEXITCODE){throw 'Movie tools failed'}
    & "$PSScriptRoot\check-movies.ps1" -Folder $Folder -FFmpeg $encoder
}finally{Pop-Location}
