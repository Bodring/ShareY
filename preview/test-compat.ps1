param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test",
  [ValidateSet('after','editor','routes','geometry','capture','projects')][string[]]$Cases=@('after','editor','routes','geometry','capture','projects'))
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$src=Join-Path $Work 'run\src'
if ((Get-Content -LiteralPath "$Work\flavor.txt" -Raw).Trim() -ne 'test'){throw 'Test build required'}
$failed=@()
foreach($name in $Cases){
  $id="$name-"+[guid]::NewGuid().ToString('N').Substring(0,8)
  $folder=New-Item -ItemType Directory -Path "$Work\compat\$id" -Force
  $bin=Join-Path "$Work\run" "$id.exe"
  Push-Location $folder.FullName
  try{
    $fixture=Join-Path $src "tests\$name.c"
    if(!(Select-String -LiteralPath $fixture -SimpleMatch '#include "PrivateClipboard.h"')){throw "Missing clipboard substitute in $name"}
    clang -DPREVIEW_TEST -std=c17 -O2 -Wall -Wextra -Wno-unused-function -I $src -municode $fixture "$src\tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
    if($LASTEXITCODE){throw "$name fixture build failed"}
    $fixtureArgs=@()
    if($name -eq 'projects'){$fixtureArgs=@((Join-Path $Work 'run\shared\tests\projects\layers.sharey'))}
    & $bin @fixtureArgs | Tee-Object -FilePath "$Work\qa\native-$name.log"
    if($LASTEXITCODE){$failed+=$name}
  }finally{Pop-Location}
}
if($failed){throw "Failed native checks $failed"}
