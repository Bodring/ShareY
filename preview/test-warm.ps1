param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if((Get-Content -LiteralPath "$Work/preview4.variant" -Raw).Trim() -ne 'test'){throw 'Choose a ShareY 1.0.0 -Test build tree'}
$src=Join-Path $Work 'run\src'
$out=Join-Path $Work 'qa'
New-Item -Path $out -ItemType Directory -Force | Out-Null
$test=Join-Path $out 'warm-test.exe'
clang -std=c17 -O2 -Wall -Wextra -Wno-unused-function -I $src -municode "$PSScriptRoot\WarmTest.c" "$src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $test
if($LASTEXITCODE){throw 'Could not compile the capture test'}
$fixture=Join-Path $out ("warm-"+[guid]::NewGuid().ToString("N"))
New-Item -Path "$fixture\engine-test" -ItemType Directory -Force | Out-Null
Push-Location -LiteralPath $fixture
try {
    $exe=Join-Path $Work 'run\engine\LiteCapture.exe'
    $assembly=if(Test-Path "$Work/framework-worker"){$exe}else{Join-Path $Work 'run\engine\LiteCapture.dll'}
    Get-FileHash -LiteralPath $assembly | Select-Object -ExpandProperty Hash
    & $test $exe | Tee-Object -FilePath "$out\warm-test.log"
    if($LASTEXITCODE){throw 'Warm session test failed'}
    if(!(Select-String -Quiet -LiteralPath 'engine-test.log' -Pattern 'Early crop: 90x45, pixels OK')){throw 'Crop was not verified'}
} finally {Pop-Location}
