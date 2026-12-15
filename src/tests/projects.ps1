# Run from a local Windows build with its matching MarkPaint.dll, MarkProject.dll and resources.
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$repo=Split-Path -Parent $src
$folder=New-Item -ItemType Directory -Path (Join-Path (Split-Path -Parent $repo) ("ProjectTest-"+[Guid]::NewGuid().ToString("N").Substring(0,10)))
$bin=Join-Path $repo ($folder.Name+'.exe')
Push-Location $folder.FullName
try {
    clang -std=c17 -O2 -Wall -Wextra -Werror -municode "$PSScriptRoot/projects.c" "$src/tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -o $bin
    if($LASTEXITCODE){throw 'Project fixture compilation failed'}
    & $bin (Join-Path $repo 'shared\tests\projects\layers.sharey')
    if($LASTEXITCODE){throw "Project checks failed ($LASTEXITCODE) in $folder"}
    Write-Output "Project samples in $folder"
} finally {
    Pop-Location
    if(Test-Path -LiteralPath $bin){Move-Item -LiteralPath $bin -Destination $folder.FullName}
}
