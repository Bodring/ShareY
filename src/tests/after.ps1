# Requires a full build. Use -PrivateStation on hosts that allow creation of
# a noninteractive window station for a real, separate Win32 clipboard.
param([switch]$PrivateStation)
$options=@()
if($PrivateStation){$options+='-DTEST_STATION'}
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$repo=Split-Path -Parent $src
$folder=New-Item -ItemType Directory -Path (Join-Path (Split-Path -Parent $repo) ("AfterTest-"+[Guid]::NewGuid().ToString("N").Substring(0,10)))
$bin=Join-Path $repo ($folder.Name+'.exe')
Push-Location $folder.FullName
try {
    clang @options -std=c17 -O2 -Wall -Wextra -municode "$PSScriptRoot/after.c" "$src/tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
    if($LASTEXITCODE){throw 'Clipboard fixture compilation failed'}
    & $bin
    if($LASTEXITCODE){throw "Private clipboard test failed ($LASTEXITCODE) in $folder"}
} finally {
    Pop-Location
    if(Test-Path -LiteralPath $bin){Move-Item -LiteralPath $bin -Destination $folder.FullName}
}
