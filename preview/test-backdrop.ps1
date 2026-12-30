param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test",[switch]$Sanitize)
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$lab=(New-Item -ItemType Directory -Path (Join-Path $Work ('blur-'+[guid]::NewGuid().ToString('N').Substring(0,8)))).FullName
[string[]]$flags=if($Sanitize){@('-fsanitize=address,undefined','-fno-sanitize-recover=all')}else{@('-mguard=cf')}
$exe=Join-Path $lab 'backdrop-test.exe'
& clang -std=c17 -Wall -Wextra -Werror -O2 -fstack-protector-strong @flags "$PSScriptRoot/BackdropTest.c" -o $exe -lgdi32 -luser32
if($LASTEXITCODE){throw 'Backdrop fixture build failed'}
& $exe
if($LASTEXITCODE){throw "Backdrop fixture failed ($LASTEXITCODE)"}
