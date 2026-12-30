# Build the in-memory capture substitute beside a private copy of the bundled apphost.
param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run/src'
$runtime=Join-Path $Work 'run/engine'
$qa=Join-Path $Work 'qa'
if(!(Test-Path -LiteralPath $qa)){New-Item -ItemType Directory -Path $qa|Out-Null}
$out=Join-Path $qa ('window-'+[guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $out|Out-Null
$compact=Test-Path "$Work/framework-worker"
$binary=if($compact){'LiteCapture.exe'}else{'LiteCapture.dll'}
$engine=Join-Path $runtime $binary
Copy-Item -LiteralPath $engine -Destination "$out/worker.bin"
if($compact){Copy-Item -LiteralPath "$runtime/LiteCapture.exe.config" -Destination $out}
else{Copy-Item -LiteralPath "$runtime/LiteCapture.exe","$runtime/LiteCapture.runtimeconfig.json" -Destination $out}
$libraries=Get-ChildItem -LiteralPath $runtime -File -Filter '*.dll'|Where-Object {
    $_.Name -match '^(Microsoft\.Bcl\.|System\.|Microsoft\.Win32\.|mscorlib\.|netstandard\.|hostfxr\.|hostpolicy\.|coreclr\.|clr(gc|jit|etwrc)|vcruntime|(?:lib)?SkiaSharp\.)'
}
try {
$libraries|Copy-Item -Destination $out
$compiler=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Roslyn\bincore\csc.dll"|Select-Object -Last 1
$refs=@('System.Private.CoreLib','System.Runtime','System.Runtime.InteropServices','SkiaSharp')|ForEach-Object{"/r:$out\$_.dll"}
if($compact){$refs=@(& "$PSScriptRoot/framework/fixture.ps1" -Source $src -Destination $out)}
dotnet $compiler.FullName /nologo /noconfig /nostdlib /target:winexe /optimize+ "/out:$out\$binary" @refs "$PSScriptRoot/TestWindow.cs"
if($LASTEXITCODE){throw "Window tests failed to compile"}
clang++ -std=c++17 -O2 -static -shared -Wall -Wextra -I $src "$PSScriptRoot/TestWindow.cpp" -luser32 -lgdi32 -ldwmapi -o "$out/ScreenCapture.dll"
if($LASTEXITCODE){throw "Window fixture failed to compile"}
$result=Start-Process -WindowStyle Hidden -Wait -PassThru -FilePath "$out/LiteCapture.exe" -WorkingDirectory $out
if(Test-Path -LiteralPath "$out/window-test.log"){Get-Content -LiteralPath "$out/window-test.log"}
if($result.ExitCode){throw "Window capture tests failed ($($result.ExitCode))"}
} finally {
    # Keep the small fixtures and log, not another full .NET runtime per run.
    if((Resolve-Path -LiteralPath $out).Path -eq $out -and !(Get-Item -LiteralPath $out).LinkType){
        foreach($file in $libraries){
            $copy=Join-Path $out $file.Name
            if(Test-Path -LiteralPath $copy){Remove-Item -LiteralPath $copy}
        }
    }
}
