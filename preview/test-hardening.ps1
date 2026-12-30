# Check the resulting files rather than assuming the linker honoured the switches.
param([string]$Folder="$PSScriptRoot\..\..\work\sharey-four\test\run")
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Folder).Path
$native=@('ShareY.Core.dll','engine/ScreenCapture.dll','engine/ImageExport.dll','engine/PreviewPdf.dll',
    'engine/GalleryWorker.exe','engine/MarkPaint.dll','engine/MarkProject.dll','engine/LiteCapture.exe')
$managed=@('ShareY Preview.exe','engine/LiteCapture.dll')
if(Test-Path -LiteralPath "$root/engine/LiteCapture.exe.config"){
    $native=@($native|Where-Object {$_ -ne 'engine/LiteCapture.exe'})
    $managed=@('ShareY Preview.exe','engine/LiteCapture.exe')
}
$engine=Get-ChildItem -LiteralPath "$root/engine" -File -Recurse |
    Where-Object {$_.Extension -in '.dll','.exe'} |
    ForEach-Object {$_.FullName.Substring($root.Length+1).Replace('\','/')}
$more=@($engine|Where-Object {$_ -notin ($native+$managed)})
$guarded=0
$wide=0
foreach($name in ($native+$managed+$more)){
    $target=Join-Path $root $name
    $pe=(& llvm-readobj --file-headers --sections --coff-load-config $target) -join "`n"
    if($LASTEXITCODE -ne 0){throw "Cannot inspect $name"}
    $flags=@('DYNAMIC_BASE','NX_COMPAT')
    if($pe -match 'AddressSize: 64bit'){
        $wide++
        $flags+='HIGH_ENTROPY_VA'
    }elseif($name -eq 'engine/LiteCapture.dll'){
        # The IL assembly is AnyCPU. Its bundled app host is 64-bit.
        $flags+='HIGH_ENTROPY_VA'
    }elseif($name -in ($native+$managed)){throw "Not an x64 build: $name"}
    foreach($flag in $flags){
        if(!$pe.Contains("IMAGE_DLL_CHARACTERISTICS_$flag (")){throw "Missing $flag in $name"}
    }
    $sections=$pe -split '(?m)^\s*Section \{'
    if($sections.Count -lt 2){throw "No section headers in $name"}
    foreach($section in $sections){
        if($section.Contains('IMAGE_SCN_MEM_EXECUTE') -and $section.Contains('IMAGE_SCN_MEM_WRITE')){
            throw "Writable executable section in $name"
        }
    }
    $detail=if($managed -contains $name){'managed'}else{'dependency'}
    $compactEncoder=$false
    if($name -eq 'engine/ffmpeg.exe'){
        $hash=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
        $approved=Get-Content -LiteralPath "$PSScriptRoot/encoder/approved.txt"
        if(!($approved -match "^$hash\s")){throw "Unknown encoder in $name"}
        $compactEncoder=[bool]($approved -match "^$hash\s+ffmpeg-9\.1-sharey-x64$")
    }
    if($pe.Contains('IMAGE_DLL_CHARACTERISTICS_GUARD_CF ') -or $native -contains $name -or $compactEncoder){
        if(!$pe.Contains('IMAGE_DLL_CHARACTERISTICS_GUARD_CF ') -or !$pe.Contains('CF_INSTRUMENTED ') -or
           !$pe.Contains('CF_FUNCTION_TABLE_PRESENT ') -or $pe -notmatch 'GuardCFFunctionCount:\s+([1-9]\d*)'){
            throw "Missing Control Flow Guard instrumentation or targets in $name"
        }
        $detail="CFG entries $($Matches[1])"
        $guarded++
    }
    if($name -in ($native+$managed) -or $name -eq 'engine/ffmpeg.exe'){
        Write-Output "$name - ASLR, high entropy, DEP, separate code and data, $detail"
    }
}
$total=$native.Count+$managed.Count+$more.Count
Write-Output "$total PE images checked for ASLR, DEP and W^X. High entropy on $wide x64 images. CFG tables on $guarded images."
$versions=@($managed|ForEach-Object {[Diagnostics.FileVersionInfo]::GetVersionInfo((Join-Path $root $_)).ProductVersion})
if(!$versions[0] -or $versions[0] -ne $versions[1]){throw "Different product versions $versions"}
Write-Output "Product version $($versions[0])"
Write-Output 'DONE'
