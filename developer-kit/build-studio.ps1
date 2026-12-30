param([string]$OutDir="$PSScriptRoot\bin",[switch]$Test)
$ErrorActionPreference='Stop'
$fx=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
$contract=Join-Path $PSScriptRoot 'LayoutSpec.cs'
if(!(Test-Path -LiteralPath $contract)){$contract=Join-Path $PSScriptRoot '..\preview\LayoutSpec.cs'}
$contract=(Resolve-Path -LiteralPath $contract).Path
if(!(Test-Path -LiteralPath $OutDir)){New-Item -ItemType Directory -Path $OutDir | Out-Null}
$OutDir=(Resolve-Path -LiteralPath $OutDir).Path
$exe=Join-Path $OutDir $(if($Test){'LayoutStudio.Test.exe'}else{'LayoutStudio.exe'})
$flags=@('/nologo','/noconfig','/nostdlib','/codepage:65001','/target:winexe','/platform:x64','/optimize+',"/out:$exe","/win32manifest:$PSScriptRoot\Tool.manifest")
foreach($assembly in @('mscorlib','System','System.Core','System.Drawing','System.Windows.Forms')){
    $flags+="/r:$fx\$assembly.dll"
}
if($Test){$flags+='/define:STUDIO_TEST'}
& "$fx\csc.exe" @flags "$contract" "$PSScriptRoot\StudioDocument.cs" "$PSScriptRoot\LayoutStudio.cs" "$PSScriptRoot\StudioPreview.cs"
if($LASTEXITCODE){throw 'Layout Studio build failed'}
Write-Output $exe
