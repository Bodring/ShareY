# Package the public 1.0.0 ZIP as-is. This does not touch the user's running application.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][string]$Work,
    [string]$ISCC,
    [switch]$VerifyOnly
)
$ErrorActionPreference = 'Stop'
$zip = (Get-Item -LiteralPath $Archive).FullName
$digest = '2b2d9c6cc3fd4d52cdc008ba827e047ed469f72c07a7b7949998a2de90cf1beb'
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $digest) {
    throw 'Expected the published ShareY-1.0.0-win-x64.zip. No installer was built.'
}
$base = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Work)
if (Test-Path -LiteralPath $base) { throw 'Use a new build directory.' }
$stage = Join-Path $base 'payload'
$source = Join-Path $stage 'ShareY 1.0.0'
$out = Join-Path $base 'out'
$exe = Join-Path $out 'ShareY-1.0.0-Setup-x64.exe'
$null = [IO.Directory]::CreateDirectory($stage)
Add-Type -AssemblyName System.IO.Compression.FileSystem
# The digest pins file names and contents, including the launcher and license notices.
[IO.Compression.ZipFile]::ExtractToDirectory($zip, $stage)
$items = @(Get-ChildItem -LiteralPath $source -Recurse -File -Force)
if ($items.Count -ne 248 -or ($items | Measure-Object Length -Sum).Sum -ne 52339301 -or
    (Test-Path -LiteralPath "$source\Data") -or (Test-Path -LiteralPath "$source\Modules")) {
    throw 'Unexpected contents of the application directory.'
}
if ([Diagnostics.FileVersionInfo]::GetVersionInfo("$source\ShareY.exe").ProductVersion -cne '1.0.0' -or
    (Get-FileHash -LiteralPath "$source\engine\ffmpeg.exe").Hash -ne 'a2a0c574531bc5f58197a3d7e865cdd66a9e65a8711d4a043d6c4a2a41024b46') {
    throw 'Unexpected application or encoder version.'
}
$longest = ($items | ForEach-Object { $_.FullName.Length - $source.Length } | Measure-Object -Maximum).Maximum
if ($longest -gt 98) { throw 'Installer path budget no longer fits this payload.' }
Write-Output "Verified $($items.Count) files, $longest characters in the longest relative path."
if ($VerifyOnly) { return }
if (!$ISCC) { throw 'Supply -ISCC with the path to the Inno Setup 7.1.1 x64 compiler.' }
$compiler = (Get-Item -LiteralPath $ISCC).FullName
if ([Diagnostics.FileVersionInfo]::GetVersionInfo($compiler).FileVersion -notmatch '^7\.1\.1\b') {
    throw 'Use the same Inno Setup 7.1.1 compiler as the release build.'
}
$null = [IO.Directory]::CreateDirectory($out)
& $compiler '/Qp' "/DSourceRoot=$source" "/O$out" "$PSScriptRoot\ShareY.iss"
if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Installer compilation failed.' }
$check = [Diagnostics.FileVersionInfo]::GetVersionInfo($exe)
if ($check.FileVersion -notmatch '^1\.0\.0(\.0)?$' -or $check.ProductName -ne 'ShareY') {
    throw "Incorrect installer version or product name ($($check.FileVersion), $($check.ProductName))."
}
$hash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -LiteralPath "$exe.sha256" -Value "$hash  $([IO.Path]::GetFileName($exe))" -Encoding ascii
Write-Output "Installer SHA-256 $hash"
