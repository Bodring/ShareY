param(
    [Parameter(Mandatory=$true)][string]$AppDirectory,
    [Parameter(Mandatory=$true)][string]$Setup,
    [Parameter(Mandatory=$true)][version]$Version
)
$ErrorActionPreference = 'Stop'
if ($Version.Build -lt 0 -or $Version.Revision -ge 0) {
    throw 'Expected a three-part public release version.'
}
$build = $null
foreach ($path in @((Join-Path $AppDirectory 'ShareY.exe'),
                    (Join-Path $AppDirectory 'engine\LiteCapture.dll'), $Setup)) {
    $info = (Get-Item -LiteralPath $path).VersionInfo
    $fixed = [version]::new($info.FileMajorPart, $info.FileMinorPart, $info.FileBuildPart, $info.FilePrivatePart)
    if ($info.IsPreRelease -or $info.IsDebug -or $info.ProductVersion -cne $Version.ToString() -or
        $fixed.ToString(3) -ne $Version.ToString() -or ($null -ne $build -and $fixed -ne $build)) {
        throw "Unexpected release metadata in $path (product $($info.ProductVersion), file $fixed)."
    }
    $build = $fixed
}
Write-Output "Verified ShareY, LiteCapture and Setup version $Version (build $build)."
