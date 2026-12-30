# Build only in a disposable directory. A normal ShareY build never uses the network.
[CmdletBinding()]
param(
 [Parameter(Mandatory)][string]$Work,
 [string]$Cache,
 [switch]$Download,
 [string]$Python='python',
 [string]$GitBin
)
$ErrorActionPreference='Stop'
$ff=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Work)
if($ff -match '\s'){throw 'FFmpeg configure requires a build path without spaces.'}
if(Test-Path -LiteralPath $ff){throw 'Use a new build directory.'}
$git=(Get-Command git).Source
if(!$GitBin){$GitBin=Join-Path (Split-Path -Parent (Split-Path -Parent $git)) 'usr/bin'}
if(!(Test-Path -LiteralPath "$GitBin/bash.exe")){throw 'Supply -GitBin with the usr/bin directory of Git for Windows.'}
if(!$Cache -and !$Download){throw 'Select a local -Cache directory or explicitly request -Download.'}
if($Cache){$Cache=(Resolve-Path -LiteralPath $Cache).Path}
$null=New-Item -ItemType Directory -Path $ff
$inbox=(New-Item -ItemType Directory -Path "$ff/incoming").FullName
foreach($line in Get-Content "$PSScriptRoot/sources.lock"){
    if(!$line){continue}
    $pin,$name,$url=$line.Split(' ')
    if($pin -notmatch '^[0-9a-f]{64}$' -or $name -ne [IO.Path]::GetFileName($name) -or $url -notlike 'https://*'){
        throw "Bad source entry $name"
    }
    $output=Join-Path $inbox $name
    if($Cache -and (Test-Path -LiteralPath "$Cache/$name" -PathType Leaf)){
        Copy-Item -LiteralPath "$Cache/$name" -Destination $output
    }elseif($Download){
        & "$env:WINDIR/System32/curl.exe" --fail --silent --show-error --proto '=https' --proto-redir '=https' --retry 1 --max-time 180 --max-filesize 40000000 --location --output $output $url
        if($LASTEXITCODE){throw "Download failed: $name"}
    }else{throw "Missing cached source: $name"}
    if((Get-FileHash -LiteralPath $output).Hash -ne $pin){throw "Source checksum mismatch: $name"}
}
foreach($script in 'tools.py','unpack.ps1','ffmpeg.sh'){
    $text=(Get-Content -LiteralPath "$PSScriptRoot/$script" -Raw).Replace([string][char]13,'')
    [IO.File]::WriteAllText("$ff/$script",$text,[Text.UTF8Encoding]::new($false))
}
$oldPath=$env:PATH
$epoch=$env:SOURCE_DATE_EPOCH
$homeBefore=$env:GNUPGHOME
$clangBefore=$env:SHAREY_LLVM
try {
    Push-Location $ff
    try{
      $null=New-Item -ItemType Directory -Path "$ff/keyring" -Force
      $env:GNUPGHOME=(Resolve-Path './keyring').Path
      & "$gitBin/gpg.exe" --no-options --batch --no-autostart --homedir ./keyring --yes --output ./keyring/project.gpg --dearmor ./incoming/ffmpeg-devel.asc
      if($LASTEXITCODE){throw "Import exited $LASTEXITCODE"}
      $proof=& "$gitBin/gpgv.exe" --homedir ./keyring --keyring ./keyring/project.gpg --status-fd 1 ./incoming/ffmpeg-9.1.tar.xz.asc ./incoming/ffmpeg-9.1.tar.xz 2>&1
      $code=$LASTEXITCODE
      $proof | Tee-Object -FilePath ./upstream-verify.txt
      if($code -or !(($proof|Out-String) -match 'VALIDSIG FCF986EA15E6E293A5644F10B4322F04D67658D8 ')){throw "Invalid signature"}
    }finally{Pop-Location}
    $src=Join-Path $inbox "ffmpeg-9.1.tar.xz"
    if((Get-FileHash -LiteralPath $src).Hash -ne '1A4D394AE63D190A526CD052EB4415C156B5C5E2DF37EFAB41A7DE0B8FDE2433' -or !((Get-Content "$ff/upstream-verify.txt" -Raw) -match 'VALIDSIG FCF986EA15E6E293A5644F10B4322F04D67658D8 ')){throw "Wrong source"}
    if(Test-Path "$ff/ffmpeg-9.1"){throw "Use a new tree"}
    & tar.exe -xf $src -C $ff --exclude=ffmpeg-9.1/tests/ref
    if($LASTEXITCODE){throw "Source extraction failed: $LASTEXITCODE"}
    Get-Content "$ff/ffmpeg-9.1/RELEASE"
    & "$ff/unpack.ps1"
    & $Python "$ff/tools.py"
    if($LASTEXITCODE){throw 'Could not prepare the build tools'}
    $ver="217c4f9b88a06513afb7ea44d55b832d6618f80c"
    $xbase=Join-Path $ff "x265-$ver"
    $cmake=Join-Path $ff "cmake/data/bin/cmake.exe"
    $llvmBin=Split-Path -Parent (Get-Command clang).Source
    $env:PATH="$ff/cmake/data/bin;$ff/deps/clang64/bin;$llvmBin;$env:SystemRoot/System32;$env:SystemRoot"
    $env:SOURCE_DATE_EPOCH="1795133900"
    $prefix=$ff.Replace('\','/')
    $build="$prefix/encoder265"
    $flags="-O3 -fstack-protector-strong -ffunction-sections -fdata-sections -ffile-prefix-map=$prefix=."
    # The tag and distance in the tarball refer to its previous version.
    # Record the actual source used for the matching x265 bitstream signature.
    Set-Content -LiteralPath "$xbase/x265Version.txt" -Encoding ascii -Value "releasetag: 4.3`nreleasetagdistance: 115`nrepositorychangeset: 217c4f9b" -NoNewline
    & $cmake -G Ninja -B $build -S "$xbase/source" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ "-DCMAKE_CXX_FLAGS=$flags" "-DCMAKE_C_FLAGS=$flags" "-DGIT_EXECUTABLE=$git" "-DCMAKE_INSTALL_PREFIX=$prefix/encdeps" -DENABLE_CLI=OFF -DENABLE_SHARED=OFF -DENABLE_ASSEMBLY=ON -DNATIVE_BUILD=OFF -DHIGH_BIT_DEPTH=OFF *> "$ff/265configure.log"
    $status=$LASTEXITCODE
    Get-Content "$ff/265configure.log" -Tail 18
    if($status){throw "configure failed"}
    & $cmake --build $build -j 4 --target install *> "$ff/265build.log"
    $status=$LASTEXITCODE
    Get-Content "$ff/265build.log" -Tail 13
    if($status){throw "x265 build failed"}
    $env:PATH=$oldPath
    $env:SHAREY_LLVM=$llvmBin
    Push-Location $ff
    try{
        & "$GitBin/bash.exe" --noprofile --norc ./ffmpeg.sh configure *> "$ff/ffmpeg.log"
        if($LASTEXITCODE){Get-Content "$ff/ffmpeg.log" -Tail 12;throw 'FFmpeg build failed'}
    }finally{Pop-Location}
    $exe="$ff/build/ffmpeg.exe"
    $sha=(Get-FileHash -LiteralPath $exe).Hash
    Write-Output "$sha  $exe"
    $expected=((Get-Content "$PSScriptRoot/approved.txt" -First 1) -split ' ')[0]
    if($sha -ne $expected){throw 'This build differs from the validated artifact. Test before adding a new pin.'}
}finally{
    $env:PATH=$oldPath
    $env:SOURCE_DATE_EPOCH=$epoch
    $env:GNUPGHOME=$homeBefore
    $env:SHAREY_LLVM=$clangBefore
}
