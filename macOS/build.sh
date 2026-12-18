#!/bin/bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
dist="$root/dist"
arch="${SHAREY_MAC_ARCH:-$(uname -m)}"
sdk="$(xcrun --sdk macosx --show-sdk-path)"

case "$arch" in
    arm64|x86_64) ;;
    *) printf 'Unsupported macOS architecture: %s\n' "$arch" >&2; exit 1 ;;
esac

mkdir -p "$dist/module-cache"
stage="$(mktemp -d "$dist/.build.XXXXXXXX")"
trap 'rm -rf "$stage"' EXIT
app="$stage/ShareY.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
inputs=("$root"/Sources/*.swift)
if [[ "${1:-}" == --check-recording ]]; then
    inputs+=(-D LAUNCH_CHECKS "$root/Tests/RecordingChecks.swift")
fi
xcrun swiftc -import-objc-header "$root/ShareYBridge.h" -swift-version 6 -warnings-as-errors -sdk "$sdk" -target "$arch-apple-macos15.0" \
    -module-cache-path "$dist/module-cache" -parse-as-library -O -whole-module-optimization \
    "${inputs[@]}" -o "$app/Contents/MacOS/ShareY"
cp "$root/Info.plist" "$app/Contents/Info.plist"
for locale in ru en de es fr zh-Hans; do
    folder="$root/Resources/$locale.lproj"
    plutil -lint "$folder/Localizable.strings"
    mkdir -p "$app/Contents/Resources/$locale.lproj"
    cp "$folder/Localizable.strings" "$app/Contents/Resources/$locale.lproj/"
done
sips -s format icns "$root/../src/ShareY.ico" --out "$app/Contents/Resources/ShareY.icns" >/dev/null
cp "$root"/../engine/sounds/*.wav "$app/Contents/Resources/"
icons="$app/Contents/Resources/Icons"
# Classic.syi uses legacy Windows PNGs as well as SVGs. The complete
# portable set, including those originals, lives in the Classic template.
for pack in Classic Mono Pixelarticons HackerNoon Retro16 Optics; do
    source="$root/../src/IconSources/$pack"
    if [[ "$pack" == Classic ]]; then source="$root/../IconPacks/Templates/Classic"; fi
    mkdir -p "$icons/$pack"
    cp -R "$source/common" "$source/sharey" "$icons/$pack/"
done
cp "$root"/../IconPacks/Templates/Classic/*.txt "$icons/Classic/"
cp "$root"/../src/IconSources/Mono/{LICENSE,NOTICE}.txt "$icons/Mono/"
for pack in Pixelarticons HackerNoon Retro16; do
    cp "$root"/../licenses/"$pack"/*.txt "$icons/$pack/"
done
cp "$root"/../licenses/{Fugue_Icons,Icons}_license.txt "$app/Contents/Resources/"
cp "$root"/../src/IconSources/Mono/{LICENSE,NOTICE}.txt "$app/Contents/Resources/"
mkdir "$app/Contents/Resources/Browser"
cp -R "$root"/../Browser/{Chromium,Firefox} "$app/Contents/Resources/Browser/"
plutil -lint "$app/Contents/Info.plist"
local_keychain=""
identity="${SHAREY_SIGN_IDENTITY:-}"
config="$root/.signing-identity"
if [[ ! -f "$config" && -f "$HOME/.sharey-signing/identity" ]]; then
    config="$HOME/.sharey-signing/identity"
fi
if [[ -z "$identity" && -f "$config" ]]; then
    local_keychain="$HOME/.sharey-signing/build.keychain-db"
    identity="$(cat "$config")"
    [[ "$identity" =~ ^[0-9A-Fa-f]{40}$ ]] || { echo 'Invalid .signing-identity' >&2; exit 1; }
fi
if [[ -z "$identity" ]]; then
    # Read all of codesign's output. With pipefail, grep -q can cause SIGPIPE
    # and make a valid ad hoc bundle look like a signed release on rebuild.
    if [[ -d "$dist/ShareY.app" ]] && ! codesign -dv "$dist/ShareY.app" 2>&1 | grep -Fx 'Signature=adhoc' >/dev/null; then
        echo 'Refusing to replace signed ShareY with an ad hoc build. Run bash macOS/setup-signing.sh.' >&2
        exit 1
    fi
    echo 'Ad hoc build. Run bash macOS/setup-signing.sh to preserve permissions across local builds.' >&2
    identity=-
fi
if [[ -n "$local_keychain" ]]; then
    (
        set +x
        [[ "$HOME" =~ ^/[a-zA-Z0-9_./-]+$ && -f "$local_keychain" && ! -L "$local_keychain" ]] || exit 1
        password="$(cat "$HOME/.sharey-signing/password")"
        [[ "$password" =~ ^[0-9a-f]{64}$ ]] || exit 1
        # codesign also requires the explicitly selected keychain in the search list.
        paths=()
        while IFS= read -r entry; do
            [[ "$entry" =~ ^[[:space:]]*\"([^\"]+)\"$ ]] || exit 1
            paths+=("${BASH_REMATCH[1]}")
        done < <(/usr/bin/security list-keychains -d user)
        [[ ${#paths[@]} -ge 1 ]] || exit 1
        restore() {
            /usr/bin/security lock-keychain "$local_keychain" || true
            if [[ "$added" == yes ]]; then /usr/bin/security list-keychains -d user -s "${paths[@]}"; fi
        }
        added=yes
        for item in "${paths[@]}"; do
            if [[ "$item" == "$local_keychain" ]]; then added=no; fi
        done
        trap restore EXIT
        if [[ "$added" == yes ]]; then /usr/bin/security list-keychains -d user -s "${paths[@]}" "$local_keychain"; fi
        printf 'unlock-keychain -p %s %s\n' "$password" "$local_keychain" | /usr/bin/security -i >/dev/null 2>&1
        codesign --force --keychain "$local_keychain" --sign "$identity" --timestamp=none "$app"
        codesign --verify --strict -R="identifier \"com.bodring.sharey.mac\" and certificate leaf = H\"$identity\"" "$app"
        if [[ -d "$dist/ShareY.app" ]]; then
            previous="$(codesign -dr- "$dist/ShareY.app" 2>&1 | sed -n 's/^designated => //p')"
            if [[ "$previous" == *"certificate leaf"* ]]; then
                codesign --verify --strict -R="$previous" "$app"
                echo "New build satisfies the previous signing requirement."
            fi
        fi
    )
else
    codesign --force --sign "$identity" --timestamp=none "$app"
fi
codesign --verify --strict "$app"
if [[ "${1:-}" == --check-recording ]]; then
    # Keep this opt-in check and its video entirely in the disposable build stage.
    open -n -W "$app"
    cat "$stage/result.txt"
    grep -q '^PASS' "$stage/result.txt"
    exit
fi
# Publish the complete signed bundle in one operation, even on a rebuild.
xcrun swift -module-cache-path "$dist/module-cache" -e '
    import Darwin
    let source = CommandLine.arguments[1]
    let destination = CommandLine.arguments[2]
    if renamex_np(source, destination, UInt32(RENAME_EXCL)) != 0 {
        guard errno == EEXIST, renamex_np(source, destination, UInt32(RENAME_SWAP)) == 0 else {
            perror("ShareY.app")
            exit(1)
        }
    }
' "$app" "$dist/ShareY.app"
printf '%s\n' "$dist/ShareY.app"
