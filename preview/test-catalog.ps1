param([string]$Work="$PSScriptRoot\..\..\work\sharey-four\test",[ValidateRange(300,50000)][int]$Files=2500,[switch]$Sanitize)
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$lab=(New-Item -ItemType Directory -Path (Join-Path $Work ('scan-'+[guid]::NewGuid().ToString('N').Substring(0,8)))).FullName
[string[]]$flags=if($Sanitize){@('-fsanitize=address,undefined','-fno-sanitize-recover=all')}else{@('-mguard=cf')}
$parser=Join-Path $lab 'CatalogParserTest.exe'
& clang -std=c17 -Wall -Wextra -Werror -O2 -fstack-protector-strong @flags "$PSScriptRoot/CatalogParserTest.c" -o $parser
if($LASTEXITCODE){throw 'Catalog parser fixture build failed'}
& $parser
if($LASTEXITCODE){throw "Catalog parser fixture failed ($LASTEXITCODE)"}
if($Sanitize){return}
$compiler=Get-ChildItem "$env:ProgramFiles\dotnet\sdk\10.*\Roslyn\bincore\csc.dll" | Select-Object -Last 1
$fx="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"
$refs='mscorlib','System','System.Core','System.Windows.Forms','System.Drawing' | ForEach-Object {"/r:$fx\$_.dll"}
$src='Catalog','CatalogScan','GalleryProfile','CatalogBench' | ForEach-Object {Join-Path $PSScriptRoot "$_.cs"}
$exe=Join-Path $lab 'CatalogBench.exe'
& clang -std=c17 -O2 -Wall -Wextra -Werror -mguard=cf -fstack-protector-strong -static -shared -x c "$PSScriptRoot/PreviewImage.c" -o "$lab/ShareY.Core.dll" -lwindowscodecs -luser32 -lgdi32 -lole32 -luuid
if($LASTEXITCODE){throw 'Catalog reader build failed'}
dotnet $compiler.FullName /nologo /langversion:latest /noconfig /nostdlib /platform:x64 /optimize+ /deterministic+ /highentropyva+ /utf8output /define:PREVIEW_TEST "/out:$exe" @refs @src
if($LASTEXITCODE){throw 'Catalog fixture build failed'}
& $exe $Files
if($LASTEXITCODE){throw "Catalog fixture failed ($LASTEXITCODE)"}
