param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$out=Join-Path $Work 'qa'
New-Item -Path $out -ItemType Directory -Force | Out-Null
$test=Join-Path $out 'text-scroll.exe'
clang++ -DUNICODE -std=c++17 -O2 -Wall -Wextra -static "$PSScriptRoot\ScrollTest.cpp" -luser32 -lgdi32 -o $test
if($LASTEXITCODE){throw 'Could not compile the scroll test'}
& $test | Tee-Object -FilePath "$out\text-scroll.log"
if($LASTEXITCODE){throw 'Text scroll test failed'}
