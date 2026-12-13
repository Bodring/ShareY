# Reusable private-font regression test. Requires LLVM-MinGW on PATH.
# Place next to integration.c in src or src/tests. Only this harness is built.
# Pass -HeadingFont X:\Font.otf to exercise an OpenType CFF face as well.
param(
    [string]$SourceDirectory,
    [string]$BodyFont,
    [string]$HeadingFont
)
$ErrorActionPreference='Stop'
if(!$SourceDirectory){
    $SourceDirectory = if(Test-Path -LiteralPath "$PSScriptRoot/settings.h"){$PSScriptRoot}else{Split-Path $PSScriptRoot -Parent}
}
$src=(Resolve-Path -LiteralPath $SourceDirectory).Path
if(!(Test-Path -LiteralPath "$src/LocalFonts.h")){throw 'Specify -SourceDirectory pointing to ShareY/src'}
if(!$BodyFont){$BodyFont="$src/../Fonts/Inter-Regular.ttf"}
if(!$HeadingFont){$HeadingFont="$src/../Fonts/IBMPlexSans-SemiBold.ttf"}
$body=(Resolve-Path -LiteralPath $BodyFont).Path
$heading=(Resolve-Path -LiteralPath $HeadingFont).Path
$inputHash=@((Get-FileHash -LiteralPath $body).Hash, (Get-FileHash -LiteralPath $heading).Hash)
if($inputHash[0] -eq $inputHash[1]){throw 'Use two distinct font fixtures.'}
# Keep the fixture path short enough for the application MAX_PATH guard.
$run=New-Item -ItemType Directory -Path (Join-Path (Split-Path (Split-Path $src -Parent) -Parent) ("FontTest-"+[guid]::NewGuid().ToString('N').Substring(0,10)))
Write-Host "Isolated test directory is $run"
clang -municode -std=c17 -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-unused-value -O2 -static "-I$src" "$PSScriptRoot/integration.c" -o "$run/integration.exe" -lgdi32 -ladvapi32 -luser32 -lshlwapi -lshell32
if($LASTEXITCODE){throw 'Test compiler failed'}
Push-Location $run.FullName
try{
  & "$run/integration.exe" "$body" "$heading" | Tee-Object -FilePath "$run/integration-results.txt"
  if($LASTEXITCODE){throw 'Private-font test failed'}
  if((Get-FileHash -LiteralPath $body).Hash -ne $inputHash[0] -or
     (Get-FileHash -LiteralPath $heading).Hash -ne $inputHash[1]){throw 'Source fixture changed'}
} finally {Pop-Location}
