#!/bin/bash
# Install a local build, or roll back its executable without reverting live preferences.
set -euo pipefail
umask 077
root="$(cd "$(dirname "$0")" && pwd)"
app="${SHAREY_INSTALLED_APP:-$HOME/Downloads/ShareY.app}"
bundle=com.bodring.sharey.mac
backups="$HOME/Library/Application Support/ShareY Backups"
source="$root/dist/ShareY.app"
rollback=no
if [[ $# == 2 && "$1" == --rollback && "$2" =~ ^[0-9]{8}-[0-9]{6}-[0-9.]+$ ]]; then
    source="$backups/$2/ShareY-19.app.backup"
    if [[ -d "$backups/$2/ShareY.app.backup" ]]; then source="$backups/$2/ShareY.app.backup"; fi
    rollback=yes
elif [[ $# != 0 ]]; then
    echo "Usage: bash update.sh [--rollback BACKUP_NAME]" >&2
    exit 2
fi
[[ "$app" == /*/ShareY.app && -d "$app" && -O "$app" && ! -L "$app" ]]
[[ -d "$source" && -O "$source" && ! -L "$source" && ! "$source" -ef "$app" ]]
verify() {
    [[ "$(plutil -extract CFBundleIdentifier raw "$1/Contents/Info.plist")" == "$bundle" ]]
    codesign --verify --strict --deep "$1"
}
verify "$app"
version="$(plutil -extract CFBundleVersion raw "$app/Contents/Info.plist")"
[[ "$version" =~ ^[0-9.]+$ ]]
stage="$(mktemp -d "$(dirname "$app")/.sharey-update.XXXXXXXX")"
trap 'rm -rf "$stage"' EXIT
candidate="$stage/ShareY.app"
ditto "$source" "$candidate"
verify "$candidate"
if [[ "$rollback" == no ]]; then
    config="$root/.signing-identity"
    if [[ ! -f "$config" ]]; then config="$HOME/.sharey-signing/identity"; fi
    if [[ -f "$config" ]]; then
        identity="$(cat "$config")"
        [[ "$identity" =~ ^[0-9a-fA-F]{40}$ ]]
        codesign --verify --strict -R="identifier \"$bundle\" and certificate leaf = H\"$identity\"" "$candidate"
    fi
    old="$(codesign -dr- "$app" 2>&1 | sed -n 's/^designated => //p')"
    if [[ "$old" == *"certificate"* ]]; then codesign --verify --strict -R="$old" "$candidate"; fi
fi
if pgrep -x ShareY >/dev/null; then
    echo "Finish any active capture or recording and quit ShareY first." >&2
    exit 1
fi
name="$(date +%Y%m%d-%H%M%S)-$version"
backup="$backups/$name"
mkdir -p "$backups"
mkdir "$backup"
defaults export "$bundle" "$backup/preferences.plist"
plutil -lint "$backup/preferences.plist"
ditto "$app" "$backup/ShareY.app.backup"
diff -qr "$app/Contents" "$backup/ShareY.app.backup/Contents"
echo "Backup: $backup"
swapBundles() {
    /usr/bin/xcrun swift -e '
        import Darwin
        guard renamex_np(CommandLine.arguments[1],CommandLine.arguments[2],UInt32(RENAME_SWAP)) == 0
        else { perror("ShareY swap"); exit(1) }
    ' "$app" "$candidate"
}
if pgrep -x ShareY >/dev/null; then exit 1; fi
swapBundles
if ! open "$app"; then
    swapBundles
    open "$app"
    exit 1
fi
echo "Rollback: bash \"$root/update.sh\" --rollback $name"
