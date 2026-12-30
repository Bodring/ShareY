param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content -LiteralPath "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
$lab=New-Item -ItemType Directory -Path "$Work\compat\worker-fonts-$([guid]::NewGuid().ToString('N').Substring(0,8))"
New-Item -ItemType Directory -Path "$lab\engine","$lab\Fonts","$lab\Data\Fonts" -Force | Out-Null
Get-ChildItem -LiteralPath "$Work\run\Fonts" -File -Filter "*.ttf" | Copy-Item -Destination "$lab\Fonts"
$bin="$lab\engine\WorkerFontsTest.exe"
clang++ -std=c++17 -Wall -Wextra -O2 -static -municode -I "$Work\run\src" "$PSScriptRoot\WorkerFontsTest.cpp" -luser32 -lgdi32 -lshlwapi -ladvapi32 -o $bin
if($LASTEXITCODE){throw 'Font test build failed'}
Push-Location -LiteralPath $lab
try{
    & $bin | Tee-Object -FilePath "$Work\qa\worker-fonts.log"
    if($LASTEXITCODE){throw 'Incorrect realized worker font'}
}finally{Pop-Location}
