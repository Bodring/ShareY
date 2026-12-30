param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
$src=Join-Path $Work 'run\src'
$engine=Join-Path $Work 'run\engine'
$temp=New-Item -ItemType Directory -Path (Join-Path $Work ('services-'+[Guid]::NewGuid().ToString('N').Substring(0,8)))
$target=New-Item -ItemType Directory -Path "$temp\engine"
New-Item -ItemType Directory -Path "$temp\Data","$temp\Fonts","$temp\Browser\Firefox","$temp\Browser\Chromium" | Out-Null
New-Item -ItemType File -Path "$temp\test-services.marker" | Out-Null
foreach($browser in @('Firefox','Chromium')){
 Copy-Item -LiteralPath "$Work\run\Browser\$browser\manifest.json" -Destination "$temp\Browser\$browser"
}
Get-ChildItem -LiteralPath "$Work\run\Fonts" -Filter '*.ttf' -File|Copy-Item -Destination "$temp\Fonts"
$compact=Test-Path "$Work/framework-worker"
$binary=if($compact){'LiteCapture.exe'}else{'LiteCapture.dll'}
Get-ChildItem -LiteralPath $engine -File|Where-Object {
  ($_.Extension -eq '.dll' -and $_.Name -ne 'LiteCapture.dll') -or ($compact -and $_.Name -eq 'LiteCapture.exe.config') -or (!$compact -and $_.Name -in 'LiteCapture.exe','LiteCapture.runtimeconfig.json')
}|ForEach-Object {
  New-Item -ItemType HardLink -Path (Join-Path $target $_.Name) -Target $_.FullName|Out-Null
}
# Use production code, but replace all browser registry access with a private
# dictionary. The only HTTP client passed to Upload.Send is memory-backed.
$browserCode=[IO.File]::ReadAllText("$src\BrowserSetup.cs").Replace('internal static class BrowserSetup','internal static partial class BrowserSetup').Replace('Registry.CurrentUser.','MemoryKeys.')
if($browserCode.Contains('Registry.CurrentUser') -or !$browserCode.Contains('MemoryKeys.CreateSubKey')){throw 'Invalid registry substitute'}
[IO.File]::WriteAllText("$temp\BrowserFixture.cs",$browserCode)
$compiler=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Roslyn\bincore\csc.dll"|Select-Object -Last 1
$refs='System.Private.CoreLib','System.Private.Uri','System.Net.Http','System.Net.Primitives','System.Security.Cryptography.ProtectedData','System.Runtime','System.Runtime.InteropServices','System.Drawing.Primitives','System.Threading','System.Threading.Tasks','System.Collections','System.Windows.Forms','System.Windows.Forms.Primitives','System.Drawing.Common','System.ComponentModel','System.ComponentModel.Primitives','System.Memory','System.ObjectModel','System.Console','System.Security.Cryptography','System.Linq','System.Private.Windows.GdiPlus','System.Private.Windows.Core','Microsoft.Win32.Registry','System.Text.Json','System.Diagnostics.Process','System.Diagnostics.TraceSource','System.ComponentModel.TypeConverter'|ForEach-Object {"/r:$engine\$_.dll"}
clang -std=c17 -O2 -Wall -Wextra -Werror -municode "$PSScriptRoot\TransferSink.c" -o "$temp\rclone.exe"
if($LASTEXITCODE){throw 'Cannot compile process fixture'}
if($compact){$refs=@(& "$PSScriptRoot/framework/fixture.ps1" -Source $src -Destination $target.FullName)}
dotnet $compiler.FullName /nologo /noconfig /nostdlib /target:exe /optimize+ /define:PREVIEW_ENGINE "/out:$target\$binary" @refs "$src\Upload.cs" "$src\Typeface.cs" "$src\InterfaceValues.cs" "$src\InterfaceChrome.cs" "$src\DesktopText.cs" "$src\DesktopButton.cs" "$src\DialogChrome.cs" "$src\DialogScroll.cs" "$src\WorkerDialogs.cs" "$src\WorkerPalette.cs" "/resource:$src\InterfaceSpec.txt,ShareY.Interface" "/resource:$src\InterfaceDefault.txt,ShareY.InterfaceDefault" "$temp\BrowserFixture.cs" "$PSScriptRoot\ServiceFixtures.cs"
if($LASTEXITCODE){throw 'Cannot compile worker fixture'}
$probe=Start-Process -FilePath "$target\LiteCapture.exe" -WorkingDirectory $temp.FullName -WindowStyle Hidden -PassThru -RedirectStandardOutput "$temp\checks.txt" -RedirectStandardError "$temp\error.txt"
if(!$probe.WaitForExit(45000)){$probe.Kill();throw 'Service fixture deadline'}
Get-Content "$temp\checks.txt"
Get-Content "$temp\error.txt"
Write-Output "Services path $temp"
if($probe.ExitCode -or !(Select-String -LiteralPath "$temp\checks.txt" -Pattern '^DONE$')){throw 'Service checks failed'}
