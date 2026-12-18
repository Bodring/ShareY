#!/bin/bash
# One per-user identity for local development only. Do not grant system trust.
set -euo pipefail
umask 077
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
set +x
name="ShareY Private Build (com.bodring.sharey.mac)"
config="$root/.signing-identity"
dir="$HOME/.sharey-signing"
keychain="$dir/build.keychain-db"
[[ "$HOME" =~ ^/[a-zA-Z0-9_./-]+$ ]] || { echo "Use SHAREY_SIGN_IDENTITY for this home path." >&2; exit 1; }
if [[ ! -e "$dir" ]]; then
    mkdir -m 700 "$dir"
fi
[[ -d "$dir" && ! -L "$dir" && -O "$dir" && "$(stat -f '%Lp' "$dir")" == 700 ]] || exit 1
if [[ ! -f "$dir/password" && ! -e "$keychain" ]]; then
    /usr/bin/openssl rand -hex 32 > "$dir/password"
fi
password="$(cat "$dir/password")"
[[ "$password" =~ ^[0-9a-f]{64}$ && ! -L "$keychain" ]] || exit 1
# Pass only the generated secret via stdin, keeping it out of process arguments.
securityCommand() {
    printf '%s %s %s\n' "$1" "$password" "$keychain" | /usr/bin/security -i >/dev/null 2>&1
}
if [[ ! -f "$keychain" ]]; then
    securityCommand 'create-keychain -p'
fi
[[ -f "$keychain" ]] || { echo 'Cannot create ShareY keychain.' >&2; exit 1; }
work="$(mktemp -d "$dir/setup.XXXXXXXX")"
trap '/usr/bin/security lock-keychain "$keychain"; rm -rf "$work"' EXIT
securityCommand 'unlock-keychain -p'
lookup() {
    /usr/bin/security find-identity -p codesigning "$keychain" |
        awk -v name="\"$name\"" 'index($0, name) { print $2 }'
}
identity="$(lookup)"
if [[ -z "$identity" ]]; then
    cat > "$work/request.cnf" <<EOF
[req]
prompt = no
distinguished_name = dn
x509_extensions = extensions
[dn]
CN = $name
[extensions]
basicConstraints = critical,CA:FALSE
keyUsage = critical,digitalSignature
extendedKeyUsage = critical,codeSigning
EOF
    /usr/bin/openssl req -new -x509 -newkey rsa:3072 -nodes -sha256 -days 3650 \
        -config "$work/request.cnf" -keyout "$work/local.key" -out "$work/local.crt"
    cat "$work/local.crt" "$work/local.key" > "$work/local.pem"
    /usr/bin/security import "$work/local.pem" -k "$keychain" -f pemseq -x -T /usr/bin/codesign
    identity="$(lookup)"
fi
if [[ ! "$identity" =~ ^[0-9A-Fa-f]{40}$ ]]; then
    printf 'Expected a single signing identity named %s. Check Keychain Access.\n' "$name" >&2
    exit 1
fi
securityCommand 'set-key-partition-list -S apple-tool:,apple: -s -k'
# Future checkouts can reuse this user's identity without modifying the
# keychain again. Keep the certificate fingerprint out of source control.
printf '%s\n' "$identity" > "$dir/identity"
printf '%s\n' "$identity" > "$config"
printf 'Configured local signing for ShareY.\n'
