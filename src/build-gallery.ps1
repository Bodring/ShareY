# Same flags and sources for the scanner fixture and production worker.
param([switch]$Test,[switch]$ViewTest,[string[]]$VersionResource=@())
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    $objects=foreach($name in 'decode','identify','quirc','version_db'){
        clang -DQUIRC_MAX_REGIONS=8192 -std=c17 -O2 -fstack-protector-strong -c "third_party/quirc/$name.c" -o "quirc-$name.o"
        if($LASTEXITCODE){throw "QR decoder failed to compile ($name)"}
        "quirc-$name.o"
    }
    $entry=if($Test){'tests/scan.cpp'}elseif($ViewTest){'tests/viewer.cpp'}else{'GalleryWorker.cpp'}
    $output=if($Test){'scan-check.exe'}elseif($ViewTest){'viewer-check.exe'}else{'..\engine\GalleryWorker.exe'}
    clang++ -DSHAREY_SCAN -DSHAREY_VIEW -std=c++17 -O2 -Wall -Wextra -fstack-protector-strong -municode -static -s $entry @objects @VersionResource -luser32 -lgdi32 -lruntimeobject -lshcore -lshlwapi -lwindowscodecs -lole32 -luuid -lgdiplus -lcrypt32 -lmsimg32 -lshell32 -ldwmapi -lcomctl32 -o $output
    if($LASTEXITCODE){throw 'Gallery worker failed to compile'}
} finally {Pop-Location}
