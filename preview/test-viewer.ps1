param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run\src'
if((Get-Content "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
& "$src\build-gallery.ps1" -ViewTest
if($LASTEXITCODE){throw 'Classic viewer checks did not compile'}
$temp=New-Item -ItemType Directory -Path (Join-Path $Work ('viewer-'+[Guid]::NewGuid().ToString('N').Substring(0,8)))
Push-Location $temp
try {
    & "$src\viewer-check.exe"|Tee-Object -FilePath "$Work\qa\native-viewer.log"
    if($LASTEXITCODE){throw 'Classic viewer checks failed'}
} finally {Pop-Location}
