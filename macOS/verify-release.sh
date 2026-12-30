#!/bin/bash
# Inspect the Mac 1.0.0 packages independently of the older Swift source tree.
set -euo pipefail
[[ $# == 1 ]] || { echo "Usage: bash macOS/verify-release.sh ARCHIVE_DIRECTORY" >&2; exit 2; }
base="$(cd "$1" && pwd)"
stage="$(mktemp -d "${TMPDIR:-/tmp}/sharey-verify.XXXXXXXX")"
trap 'rm -rf "$stage"' EXIT
check() {
    local arch="$1" sha="$2" archive="$base/ShareY-1.0.0-macOS-$1.zip" bundle plist
    echo "$sha  $archive" | shasum -a 256 -c -
    unzip -tq "$archive"
    ditto -x -k "$archive" "$stage/$arch"
    bundle="$stage/$arch/ShareY.app"
    plist="$bundle/Contents/Info.plist"
    [[ $(plutil -extract CFBundleIdentifier raw "$plist") == com.bodring.sharey.mac ]]
    [[ $(plutil -extract CFBundleShortVersionString raw "$plist") == 1.0.0 ]]
    [[ $(plutil -extract CFBundleVersion raw "$plist") == 1.0.0 ]]
    [[ $(plutil -extract LSMinimumSystemVersion raw "$plist") == 15.0 ]]
    for locale in ru en de es fr zh-Hans; do
        plutil -lint "$bundle/Contents/Resources/$locale.lproj/Localizable.strings"
    done
    local bin="$bundle/Contents/MacOS/ShareY"
    [[ -x "$bin" ]]
    if [[ "$arch" == universal ]]; then
        lipo "$bin" -verify_arch arm64 x86_64
    else
        [[ $(lipo -archs "$bin") == arm64 ]]
    fi
    codesign --verify --strict --deep --all-architectures "$bundle"
    echo "ShareY 1.0.0 $arch verified"
}
check arm64 5b6483d7ba232750af8b6e597c170cd6888c8033f3419a6d3507871a0bedfe11
check universal c7b7125bacea0190e68e88d79f3b936197ff11bc441e6d685429261b1e6fcbdf
diff -qr "$stage/arm64/ShareY.app/Contents/Resources" "$stage/universal/ShareY.app/Contents/Resources"
