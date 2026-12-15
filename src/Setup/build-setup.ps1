param(
    [Parameter(Mandatory=$true)][string]$Archive,
    [Parameter(Mandatory=$true)][string]$Output
)
$ErrorActionPreference = 'Stop'
$archiveFile = (Get-Item -LiteralPath $Archive).FullName
$target = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (!(Test-Path -LiteralPath $compiler)) { throw '.NET Framework x64 csc.exe was not found.' }
if ([IO.Path]::GetExtension($target) -ine '.exe' -or [IO.Path]::GetExtension($archiveFile) -ine '.zip') {
    throw 'Expected -Archive input.zip -Output setup.exe'
}
if (Test-Path -LiteralPath $target) { throw 'Choose a new output filename. Existing files are never overwritten.' }
if ($archiveFile.Contains(',')) { throw 'Please choose an archive path without commas for csc /resource.' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead($archiveFile)
try {
    $items = @($zip.Entries | ForEach-Object { $_.FullName.Replace('\','/') })
    foreach ($file in 'ShareY/ShareY.exe','ShareY/engine/LiteCapture.exe','ShareY/engine/LiteCapture.dll','ShareY/engine/ImageExport.dll','ShareY/engine/ScreenCapture.dll','ShareY/engine/GalleryWorker.exe') {
        if ($items -notcontains $file) { throw "Missing $file in the portable archive." }
    }
} finally { $zip.Dispose() }
$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $archiveFile).Hash
$icon = (Get-Item -LiteralPath (Join-Path $PSScriptRoot '..\ShareY.ico')).FullName
$manifest = Join-Path $PSScriptRoot 'Setup.manifest'
$dest = [IO.Path]::GetDirectoryName($target)
[IO.Directory]::CreateDirectory($dest) | Out-Null
$stage = Join-Path $dest ('ShareY-setup-' + [Guid]::NewGuid().ToString('N') + '.exe')
$options = @('/nologo','/target:winexe','/platform:x64','/codepage:65001','/optimize+','/warn:4',
    '/reference:System.dll','/reference:System.Core.dll','/reference:System.Drawing.dll',
    '/reference:System.Windows.Forms.dll','/reference:System.IO.Compression.dll',
    "/win32icon:$icon","/win32manifest:$manifest","/resource:$archiveFile,Portable.$hash.zip,private",
    "/out:$stage",(Join-Path $PSScriptRoot 'Installer.cs'),(Join-Path $PSScriptRoot 'SetupForm.cs'))
& $compiler @options
if ($LASTEXITCODE -ne 0) { throw "csc.exe failed ($LASTEXITCODE)." }
[IO.File]::Move($stage,$target)
Get-Item -LiteralPath $target | Select-Object FullName,Length
