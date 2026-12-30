#!/usr/bin/env bash
set -euo pipefail
export PATH=/usr/bin:/c/Windows/System32
cd "$(dirname "$0")"
root="$(pwd -P)"
export PATH="$root/deps/clang64/bin:$root/deps/usr/bin:/usr/bin:$(cygpath -u "$SHAREY_LLVM"):/c/Windows/System32"
export PKG_CONFIG_PATH="$root/encdeps/lib/pkgconfig:$root/deps/clang64/lib/pkgconfig"
export PKG_CONFIG_LIBDIR="$PKG_CONFIG_PATH"
export LC_ALL=C
export LANG=C
export TMPDIR="$root/tmp"
export SOURCE_DATE_EPOCH=1795133900
export CFLAGS="-ffile-prefix-map=$(cygpath -am "$root")=."
export CXXFLAGS="$CFLAGS"
mkdir -p "$TMPDIR" build
cd build
if [ "$1" = configure ]; then
  command -v clang pkg-config make nasm
  test "$(pkg-config --modversion x265)" = "4.3"
  pkg-config --static --cflags --libs x264 x265 dav1d zlib
  # Standalone local recording and playback. Keep decoders for media in MP4.
  ../ffmpeg-9.1/configure \
    --arch=x86_64 --target-os=mingw32 --cc=clang --cxx=clang++ --ld=clang --ar=llvm-ar --nm=llvm-nm --ranlib=llvm-ranlib --strip=llvm-strip \
    --pkg-config=pkg-config --pkg-config-flags=--static --prefix=/sharey \
    --extra-cflags="-mguard=cf -fstack-protector-strong -ffunction-sections -fdata-sections -I../encdeps/include -I../deps/clang64/include" \
    --extra-ldflags="-mguard=cf -static -Wl,--gc-sections,--dynamicbase,--nxcompat,--high-entropy-va -L../encdeps/lib -L../deps/clang64/lib" \
    --enable-static --disable-shared --disable-doc --disable-debug --disable-ffplay --disable-ffprobe --disable-network --disable-autodetect \
    --enable-gpl --enable-version3 --enable-zlib --enable-libx264 --enable-libx265 --enable-libdav1d --disable-w32threads --enable-pthreads \
    --disable-encoders --enable-encoder=libx264,libx265,aac,gif,rawvideo,wrapped_avframe,pcm_s16le,png \
    --disable-muxers --enable-muxer=mp4,gif,rawvideo,null,pcm_s16le,framecrc,image2,image2pipe,hash,framehash,framemd5,md5 \
    --disable-demuxers --enable-demuxer=mov,concat,gif,pcm_s16le,rawvideo,image2,image2pipe,png_pipe,bmp_pipe,h264,hevc,aac,wav \
    --disable-indevs --enable-indev=gdigrab,lavfi --disable-outdevs --disable-protocols --enable-protocol=file,pipe,fd \
    --disable-filters --enable-filter=scale,setsar,setdar,pad,split,asplit,palettegen,paletteuse,fps,format,aformat,aresample,null,anull,trim,atrim,transpose,hflip,vflip,testsrc,testsrc2,color,sine,aevalsrc,anullsrc,amix,volume,amerge,pan,asetpts,setpts,showinfo,ashowinfo,crop,concat,framestep,metadata,abuffer,buffer,abuffersink,buffersink,hwdownload,hwupload
fi
make -j4 ffmpeg.exe
./ffmpeg.exe -hide_banner -version
