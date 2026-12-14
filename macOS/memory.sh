#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
dist="$root/dist"
mkdir -p "$dist/module-cache"
xcrun swiftc -import-objc-header "$root/ShareYBridge.h" -swift-version 6 -warnings-as-errors \
    -target "$(uname -m)-apple-macos15.0" -module-cache-path "$dist/module-cache" \
    -parse-as-library -O -whole-module-optimization -D LAUNCH_CHECKS \
    "$root"/Sources/*.swift "$root/Tests/MemoryChecks.swift" -o "$dist/MemoryChecks"
"$dist/MemoryChecks" --tray -StartInMenuBar YES | tee "$dist/memory.csv"
