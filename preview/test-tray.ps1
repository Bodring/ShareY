# Offline fixtures for the notification timer and fallback icons. No tray host.
param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference='Stop'
$Work=(Resolve-Path -LiteralPath $Work).Path
$lab=(New-Item -ItemType Directory -Path "$Work/tray-$([guid]::NewGuid().ToString('N'))").FullName
function Get-ShareYFragment([string]$Text,[string]$First,[string]$Until){
    $start=$Text.IndexOf($First,[StringComparison]::Ordinal)
    if($start -lt 0){throw "Missing $First"}
    $end=$Text.IndexOf($Until,$start,[StringComparison]::Ordinal)
    if($end -lt 0){throw "Missing $Until"}
    $Text.Substring($start,$end-$start)
}
$core=Get-Content -LiteralPath "$PSScriptRoot/PreviewCore.h" -Raw
$tick=Get-ShareYFragment $core 'static void pvRefresh(void){' 'static BOOL pvNumber('
$tail=Get-ShareYFragment $core 'runItem(trayWnd,108);return;' 'static void pvDispatch('
$tick+'static void commandTail(void){'+$tail.Substring($tail.IndexOf('}')+1) |
    Set-Content -LiteralPath "$lab/tick.inc" -Encoding utf8
$tray=Get-Content -LiteralPath "$PSScriptRoot/../src/tray.c" -Raw
$loader=Get-ShareYFragment $tray 'static BOOL loadIcons(void){' 'static void setup(POINT pt){'
$loader.Replace('loadIcons','eager').Replace('icons[','original[') |
    Set-Content -LiteralPath "$lab/legacy.inc" -Encoding utf8
Copy-Item -LiteralPath "$PSScriptRoot/../src/glyphs.bin" -Destination $lab
Push-Location -LiteralPath $lab
try{
    '102 RCDATA "glyphs.bin"' | Set-Content -LiteralPath glyph.rc -Encoding ascii
    windres glyph.rc -O coff -o glyph.o
    if($LASTEXITCODE){throw 'Tray resources failed'}
    foreach($part in 'Tick','Glyph'){
        $objects=@()
        if($part -eq 'Glyph'){$objects+='glyph.o'}
        clang -std=c17 -O2 -Wall -Wextra -Werror -static -I . "$PSScriptRoot/Tray${part}Test.c" @objects -lgdi32 -luser32 -o "$part.exe"
        if($LASTEXITCODE){throw "Tray $part compile failed"}
        & "./$part.exe"
        if($LASTEXITCODE){throw "Tray $part validation failed"}
    }
}finally{Pop-Location}
