param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test",[switch]$ResourcesOnly)
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run\src'
if((Get-Content -LiteralPath "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
if(!(Select-String -LiteralPath "$src/tests/editor.c" -SimpleMatch '#include "PrivateClipboard.h"')){throw 'Expected private test clipboard'}
$id='shade-'+[guid]::NewGuid().ToString('N').Substring(0,8)
$lab=New-Item -ItemType Directory -Path "$Work\compat\$id" -Force
$bin=Join-Path $Work "run\$id.exe"
$options=@()
$log='native-shade.log'
if($ResourcesOnly){$options=@('--resources');$log='native-shade-resources.log'}
New-Item -ItemType Directory -Path "$Work\qa" -Force | Out-Null
clang -std=c17 -O2 -DPREVIEW_TEST -Wall -Wextra -Wno-unused-function -I $src -municode "$PSScriptRoot/RecordingShadeTest.c" "$src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
if($LASTEXITCODE){throw 'Failed to build shade tests'}
Push-Location -LiteralPath $lab.FullName
try{
 & $bin @options | Tee-Object -FilePath "$Work/qa/$log"
 if($LASTEXITCODE){throw "Recording shade test failed ($LASTEXITCODE)"}
}finally{Pop-Location}
