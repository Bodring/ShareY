$ErrorActionPreference='Stop'
$prefix=Join-Path $PSScriptRoot 'deps'
$null=New-Item -ItemType Directory -Force -Path $prefix
function Expand-CodecPackage([string]$FileName,[string]$Sha256,[string]$Entries){
 $src=Join-Path (Join-Path $PSScriptRoot 'incoming') $FileName
 if((Get-FileHash -LiteralPath $src).Hash -ne $Sha256){throw "Wrong hash $FileName"}
 $members=$Entries.Split(' ')
 & "$env:WINDIR/System32/tar.exe" -xf $src -C $prefix @members
 if($LASTEXITCODE){throw "Could not unpack $FileName"}
}
Expand-CodecPackage 'mingw-w64-clang-x86_64-dav1d-1.5.4-1-any.pkg.tar.zst' '9f081f0289a6b2e30ac47c829e7e7f435c5dcf5d3d0b3f1f54101bbb521d28ec' 'clang64/include/dav1d clang64/lib/libdav1d.a clang64/lib/pkgconfig/dav1d.pc'
Expand-CodecPackage 'make-4.4.1-3-x86_64.pkg.tar.zst' 'af0bdba17f06fe037f0194069adaa31a8fe45f1a11381501896aea1fae37bd5d' 'usr/bin/make.exe'
Expand-CodecPackage 'mingw-w64-clang-x86_64-libx264-0.165.r3222.b35605a-2-any.pkg.tar.zst' '0e6d11baa62316692367a2f72fa8748ff6d9bffd8670c50b1b966b1b9bd6f19b' 'clang64/include/x264.h clang64/include/x264_config.h clang64/lib/libx264.a clang64/lib/pkgconfig/x264.pc'
Expand-CodecPackage 'mingw-w64-clang-x86_64-nasm-3.02-1-any.pkg.tar.zst' 'b338c604ae255797647cf3996da8de5fc9483f452a457a3a2ac0433c1661961e' 'clang64/bin/nasm.exe'
Expand-CodecPackage 'mingw-w64-clang-x86_64-pkgconf-1~3.0.11-3-any.pkg.tar.zst' '15ec265af47f8b08cf68b73461b478af25923f62cbd8ff200f7d53fd36325f7c' 'clang64/bin/pkg-config.exe clang64/bin/libpkgconf-8.dll'
Expand-CodecPackage 'mingw-w64-clang-x86_64-zlib-1.4-4-any.pkg.tar.zst' '90f10cc5512f191db16e3c47abf213e07c1e311357c7e2592ffc8d15b95275a6' 'clang64/bin/zlib1.dll clang64/include/zconf.h clang64/include/zlib.h clang64/lib/libz.a clang64/lib/pkgconfig/zlib.pc'
