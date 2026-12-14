# Run from a local Windows build with its matching MarkPaint.dll and resources.
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$repo=Split-Path -Parent $src
$folder=New-Item -ItemType Directory -Path (Join-Path (Split-Path -Parent $repo) ("EditorTest-"+[Guid]::NewGuid().ToString("N").Substring(0,10)))
$bin=Join-Path $repo ($folder.Name+'.exe')
Push-Location $folder.FullName
try {
    clang -std=c17 -O2 -Wall -Wextra -Werror -municode "$PSScriptRoot/editor.c" "$src/tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
    if($LASTEXITCODE){throw 'Editor fixture compilation failed'}
    & $bin
    if($LASTEXITCODE){throw "Editor checks failed ($LASTEXITCODE) in $folder"}
    Write-Output "Editor samples in $folder"
} finally {
    Pop-Location
    if(Test-Path -LiteralPath $bin){Move-Item -LiteralPath $bin -Destination $folder.FullName}
}
