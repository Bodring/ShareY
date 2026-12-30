param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test")
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run\src'
if((Get-Content -LiteralPath "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
if(!(Select-String -LiteralPath "$src/tests/editor.c" -SimpleMatch '#include "PrivateClipboard.h"')){throw 'Expected private test clipboard'}
$id='gestures-'+[guid]::NewGuid().ToString('N').Substring(0,8)
New-Item -ItemType Directory -Path "$Work/qa" -Force | Out-Null
$lab=New-Item -ItemType Directory -Path "$Work\compat\$id" -Force
$bin=Join-Path $Work "run\$id.exe"
clang -std=c17 -O2 -DPREVIEW_TEST -Wall -Wextra -Wno-unused-function -I $src -municode "$PSScriptRoot/GestureTest.c" "$src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
if($LASTEXITCODE){throw 'Failed to build native gesture tests'}
Push-Location -LiteralPath $lab.FullName
try{
 & $bin | Tee-Object -FilePath "$Work/qa/native-gestures.log"
 if($LASTEXITCODE){throw 'Editor gesture test failed'}
}finally{Pop-Location}
