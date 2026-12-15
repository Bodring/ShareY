# Run after a full build. Only generated frames are sent across the worker IPC.
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$repo=Split-Path -Parent $src
$folder=New-Item -ItemType Directory -Path (Join-Path (Split-Path -Parent $repo) ("CaptureTest-"+[Guid]::NewGuid().ToString("N").Substring(0,10)))
$bin=Join-Path $repo ($folder.Name+'.exe')
Push-Location $folder.FullName
try {
    clang -std=c17 -O2 -Wall -Wextra -municode "$PSScriptRoot/capture.c" "$src/tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
    if($LASTEXITCODE){throw 'Capture fixture compilation failed'}
    & $bin
    $code=$LASTEXITCODE
    if(Test-Path -LiteralPath 'engine-test.log'){Get-Content -LiteralPath 'engine-test.log'}
    if($code){throw "Capture checks failed ($code) in $folder"}
} finally {
    Pop-Location
    if(Test-Path -LiteralPath $bin){Move-Item -LiteralPath $bin -Destination $folder.FullName}
}
