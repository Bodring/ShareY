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
# Store non-ASCII entries with the ZIP UTF-8 flag. For example:
# [IO.Compression.ZipFile]::CreateFromDirectory($stage,$archiveFile,'Optimal',$true,[Text.Encoding]::UTF8)
# The .NET Framework installer uses the system code page for unflagged names.
$zip = [IO.Compression.ZipFile]::Open($archiveFile,[IO.Compression.ZipArchiveMode]::Read,[Text.UTF8Encoding]::new($false,$true))
try {
    $entries = $zip.Entries
    if ($null -eq $entries) { throw 'Cannot read ZIP entries. Create the payload using UTF-8.' }
    $items = @($entries | ForEach-Object { $_.FullName.Replace('\','/') })
    if ($items | Where-Object { $_.Contains([char]0xfffd) }) { throw 'Invalid ZIP entry name. Create the payload using UTF-8.' }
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
    "/out:$stage",(Join-Path $PSScriptRoot '..\WindowsVersion.cs'),
    (Join-Path $PSScriptRoot 'Installer.cs'),(Join-Path $PSScriptRoot 'SetupForm.cs'))
& $compiler @options
if ($LASTEXITCODE -ne 0) { throw "csc.exe failed ($LASTEXITCODE)." }
[IO.File]::Move($stage,$target)
Get-Item -LiteralPath $target | Select-Object FullName,Length
