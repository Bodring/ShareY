$ErrorActionPreference='Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try{
    $stamp=[Guid]::NewGuid().ToString('N').Substring(0,10)
    $cases=New-Item -ItemType Directory -Path "../../ViewerTest-$stamp"
    Write-Output $cases.FullName
    & ./build-gallery.ps1 -ViewTest
    $bin=(Resolve-Path ./viewer-check.exe).Path
    Set-Location -LiteralPath $cases.FullName
    & $bin
    if($LASTEXITCODE){throw "Viewer returned $LASTEXITCODE"}
}finally{Pop-Location}
