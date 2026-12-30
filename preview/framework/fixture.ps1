# Common compiler flags for the three isolated fixtures. The .NET Framework
# worker is the assembly itself, so a fixture must never link its output to it.
param([Parameter(Mandatory)][string]$Source,[Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$fx=Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319'
$names='mscorlib','System','System.Core','System.Windows.Forms','System.Drawing','Accessibility',
       'System.IO.Compression','System.IO.Compression.FileSystem','System.Xml','System.Xml.Linq',
       'System.Security','System.Net.Http','System.Numerics','System.Runtime.Serialization','Microsoft.CSharp'
foreach($item in $names){"/r:$fx\$item.dll"}
foreach($lib in (Get-Content "$PSScriptRoot/dependencies.json" -Raw|ConvertFrom-Json)){
    $file=Join-Path $Destination ($lib.id+'.dll')
    if((Get-FileHash -LiteralPath $file).Hash -ne $lib.sha256){throw "Unexpected library $file"}
    "/r:$file"
}
if(Test-Path -LiteralPath "$Destination/LiteCapture.exe"){throw 'Fixture output already exists'}
'/platform:x64'
'/define:PREVIEW_FRAMEWORK'
"/win32manifest:$Source\worker.manifest"
"$Source\FrameworkCompat.cs"
"$Source\BinaryPipe.cs"
