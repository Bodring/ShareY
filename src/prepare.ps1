$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$dir=Join-Path $root 'engine'
$lib=Join-Path $env:ProgramFiles ShareX
New-Item -ItemType Directory -Force $dir,"$dir\ru","$root\licenses"|Out-Null
$allowed='^(ShareX\.(HelpersLib|ScreenCaptureLib)|System(\..*)?|Microsoft\.(Win32.*|CSharp|VisualBasic.*|Windows\.SDK\.NET)|WinRT.Runtime|Accessibility|SkiaSharp|libSkiaSharp|hostfxr|hostpolicy|clrgc|clrgcexp|coreclr|clrjit|clretwrc|netstandard|mscorlib|D3DCompiler_47_cor3|Vortice\..*|SharpGen\..*|Newtonsoft\.Json|vcruntime140_cor3)\.dll$'
$unused='^(D3DCompiler_47_cor3|System\.(Linq\.(AsyncEnumerable|Parallel|Queryable)|DirectoryServices|Net\.(Mail|HttpListener|ServerSentEvents|WebSockets(\.Client)?)|Threading\.Tasks\.Dataflow|Numerics\.Tensors|Formats\.Tar|IO\.Packaging|Diagnostics\.PerformanceCounter))\.dll$'
$unusedUi='^(System\..*Design|System\.(Windows\.(Controls\.Ribbon|Input\.Manipulations|Primitives|Presentation)|Printing|Xaml)|Vortice\.MediaFoundation)\.dll$'
Get-ChildItem $lib -File -Filter '*.dll' | Where-Object {
    $_.Name -match $allowed -and $_.Name -notmatch $unused -and $_.Name -notmatch $unusedUi
} | Copy-Item -Destination $dir
# ShareX screen bounds and clipboard helpers also use Avalonia without the editor.
foreach($dependency in (Get-Content "$PSScriptRoot\capture-libraries.txt")){
    Copy-Item -LiteralPath (Join-Path $lib $dependency) -Destination $dir -Force
}
Get-ChildItem "$lib\Languages\ru" -Filter '*.dll'|Where-Object {Test-Path (Join-Path $dir ($_.Name.Replace('.resources.dll','.dll')))}|Copy-Item -Destination "$dir\ru"
foreach($tag in 'de','es','fr','zh-CN'){
    New-Item -ItemType Directory -Path "$dir\$tag" -Force|Out-Null
    foreach($component in 'ScreenCaptureLib','HelpersLib','Avalonia'){
        Copy-Item -LiteralPath "$lib\Languages\$tag\ShareX.$component.resources.dll" -Destination "$dir\$tag" -Force
    }
}
Copy-Item "$lib\Licenses\*.txt" "$root\licenses"
Copy-Item "$env:ProgramFiles\dotnet\LICENSE.txt" "$root\licenses\dotnet-license.txt"
Copy-Item "$env:ProgramFiles\dotnet\ThirdPartyNotices.txt" "$root\licenses\dotnet-notices.txt"
$runtime=Get-Content "$lib\ShareX.runtimeconfig.json" -Raw | ConvertFrom-Json -AsHashtable
$runtime.runtimeOptions.configProperties['System.Runtime.TieredPGO']=$false
$runtime |ConvertTo-Json -Depth 10 | Set-Content "$dir\LiteCapture.runtimeconfig.json" -Encoding utf8
$hostmodel=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Microsoft.NET.HostModel.dll" | Select-Object -Last 1
$null=[reflection.assembly]::LoadFrom($hostmodel.FullName)
$apphost=Get-ChildItem "$env:ProgramFiles\dotnet\packs\Microsoft.NETCore.App.Host.win-x64\10.*\runtimes\win-x64\native\apphost.exe"|Select-Object -Last 1
if(!(Test-Path "$dir\LiteCapture.exe")){[Microsoft.NET.HostModel.AppHost.HostWriter]::CreateAppHost($apphost.FullName,"$dir\LiteCapture.exe",'LiteCapture.dll',$true)}
Get-ChildItem $dir -File | Measure-Object Length -Sum
Copy-Item "$lib\ffmpeg.exe" "$dir\ffmpeg.exe" -Force
& "$PSScriptRoot\export-sounds.ps1"

