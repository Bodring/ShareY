param([Parameter(Mandatory)][string]$Before,[Parameter(Mandatory)][string]$After,
      [Parameter(Mandatory)][string]$OutDir)
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force $OutDir | Out-Null
$csv=Join-Path $OutDir viewport.csv
'version,w,h,mode,n,ms,cpu_ms,millionCycles,peakWS_MiB,peakCommit_MiB,sha256' | Set-Content $csv -Encoding ascii
foreach($name in 'before','after'){
    $root=if($name -eq 'before'){$Before}else{$After}
    $src=Join-Path $root run/src
    clang -std=c17 -O2 -DPREVIEW_TEST -Wno-unused-function -I $src -municode "$PSScriptRoot/ViewportBench.c" "$src/tray.res.o" -luser32 -lgdi32 -lshell32 -lmsimg32 -lshcore -ladvapi32 -ldwmapi -luxtheme -lcomctl32 -lole32 -luuid -lshlwapi -lcomdlg32 -lpsapi -o "$OutDir/$name.exe"
    if($LASTEXITCODE){throw "compile $name"}
}
function Compare-Viewport($w,$h,$mode,$count,$newCount){
    $hash=$null
    foreach($name in 'before','after'){
        $n=if($name -eq 'after'){$newCount}else{$count}
        $line=& "$OutDir/$name.exe" $w $h $mode $n
        if($LASTEXITCODE -or $line -notmatch ',([a-f0-9]{64})$'){throw "draw $name $w $h $mode"}
        "$name,$line" | Add-Content $csv -Encoding ascii
        if($hash -and $hash -ne $Matches[1]){throw "pixel mismatch $w $h $mode"}
        $hash=$Matches[1]
    }
}
foreach($mode in 2,3,5,6,7){Compare-Viewport 2161 1153 $mode 1 1}
foreach($i in 0..3){
    $w=@(1920,2560,3840,7680)[$i]
    $h=$w*9/16
    $n=@(10,6,4,2)[$i]
    Compare-Viewport $w $h 0 $n $n
    $n=@(60,40,15,5)[$i]
    Compare-Viewport $w $h 1 $n $n
    Compare-Viewport $w $h 4 (@(2,1,1,1)[$i]) (@(7,6,5,2)[$i])
}
