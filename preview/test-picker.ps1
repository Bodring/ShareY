param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run\src'
$out=Join-Path $Work 'qa'
New-Item -Path $out -ItemType Directory -Force | Out-Null
$test=Join-Path $out 'picker-test.exe'
clang -std=c17 -O2 -Wall -Wextra -Wno-unused-function -I $src -municode "$PSScriptRoot\PickerTest.c" "$src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $test
if($LASTEXITCODE){throw 'Could not compile the picker test'}
& $test | Tee-Object -FilePath "$out\picker-test.log"
if($LASTEXITCODE){throw 'Picker test failed'}
