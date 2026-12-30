param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test",[string]$Source)
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
if(!$Source){$Source=Join-Path $Work 'run\src'}
if(!(Select-String -LiteralPath "$Source\settings.h" -SimpleMatch '#include "PreviewPrefs.h"')){
    throw 'Stage the Preview sources first'
}
$lab=New-Item -ItemType Directory -Path (Join-Path $Work ('prefs-'+[guid]::NewGuid().ToString('N').Substring(0,8)))
$bin=Join-Path $lab.FullName 'PrefsTest.exe'
clang -std=c17 -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-variable -municode -static -fstack-protector-strong -mguard=cf -I $Source "$PSScriptRoot\PrefsTest.c" -lshlwapi -lshell32 -luser32 -lgdi32 -ladvapi32 -o $bin
if($LASTEXITCODE){throw 'Profile fixture compilation failed'}
Push-Location -LiteralPath $lab.FullName
try{
    & $bin
    if($LASTEXITCODE){throw "Profile fixture failed ($LASTEXITCODE)"}
}finally{Pop-Location}
