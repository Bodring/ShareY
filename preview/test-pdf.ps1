param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run\src'
$dir=Join-Path $Work 'run\engine'
$test=New-Item -ItemType Directory -Path (Join-Path $Work ('pdf-'+[Guid]::NewGuid().ToString('N')))
New-Item -ItemType Directory -Path "$Work/qa" -Force|Out-Null
$compiler=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Roslyn\bincore\csc.dll"|Select-Object -Last 1
$refs='System.Private.CoreLib','System.Private.Uri','System.Runtime','System.Runtime.InteropServices','System.Drawing.Primitives','System.Threading','System.Threading.Tasks','System.Collections','Microsoft.Win32.Registry','System.ComponentModel.TypeConverter','System.Windows.Forms','System.Windows.Forms.Primitives','System.Drawing.Common','SkiaSharp','System.ComponentModel','System.ComponentModel.Primitives','System.Memory','System.ObjectModel','System.Console','System.Security.Cryptography','System.Linq','System.Private.Windows.GdiPlus','System.Private.Windows.Core'|ForEach-Object {"/r:$dir\$_.dll"}
$compact=Test-Path "$Work/framework-worker"
$binary=if($compact){'LiteCapture.exe'}else{'LiteCapture.dll'}
$files=Get-ChildItem -LiteralPath $dir -File | Where-Object {
  ($_.Extension -eq '.dll' -and $_.Name -notin 'LiteCapture.dll','Microsoft.Windows.SDK.NET.dll') -or
  ($compact -and $_.Name -eq 'LiteCapture.exe.config') -or (!$compact -and $_.Name -in 'LiteCapture.exe','LiteCapture.runtimeconfig.json')
}
Push-Location $test
try {
  # Private apphost running only the synthetic document test.
  $files|Copy-Item -Destination $test.FullName
  if($compact){$refs=@(& "$PSScriptRoot/framework/fixture.ps1" -Source $src -Destination $test.FullName)}
  dotnet $compiler.FullName /nologo /noconfig /nostdlib /target:exe /optimize+ "/out:$test\$binary" /define:PREVIEW_ENGINE @refs "$src\Typeface.cs" "$src\InterfaceValues.cs" "$src\InterfaceChrome.cs" "$src\DesktopText.cs" "$src\DesktopButton.cs" "$src\DialogChrome.cs" "$src\DialogScroll.cs" "$src\WorkerDialogs.cs" "$src\WorkerPalette.cs" "/resource:$src\InterfaceSpec.txt,ShareY.Interface" "/resource:$src\InterfaceDefault.txt,ShareY.InterfaceDefault" "$src\tests\PdfChecks.cs" "$src\tests\TestPdf.cs" "$src\PdfSource.cs" "$src\PdfNative.cs"
  if($LASTEXITCODE){throw 'Cannot compile PDF test'}
  $probe=Start-Process -FilePath "$test\LiteCapture.exe" -WorkingDirectory $test.FullName -WindowStyle Hidden -PassThru -Wait -RedirectStandardOutput "$test\pdf-check.txt" -RedirectStandardError "$test\error.txt"
  Get-Content "$test\error.txt"
  Get-Content "$test\pdf-check.txt"|Tee-Object -FilePath "$Work\qa\native-pdf.log"
  if($probe.ExitCode -or !(Select-String -LiteralPath "$test\pdf-check.txt" -SimpleMatch '14 crops')){throw 'PDF checks failed'}
} finally {
  Pop-Location
  if((Resolve-Path -LiteralPath $test.FullName).Path -eq $test.FullName -and !(Get-Item -LiteralPath $test.FullName).LinkType){
    foreach($file in $files){
      $copy=Join-Path $test.FullName $file.Name
      if(Test-Path -LiteralPath $copy){Remove-Item -LiteralPath $copy}
    }
  }
}
