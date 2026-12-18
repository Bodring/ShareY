#!/bin/bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
dist="$root/dist"
sdk="$(xcrun --sdk macosx --show-sdk-path)"
mkdir -p "$dist/module-cache"
if [[ "${1:-}" == --performance ]]; then
    xcrun swiftc -import-objc-header "$root/ShareYBridge.h" -swift-version 6 -warnings-as-errors -sdk "$sdk" -target "$(uname -m)-apple-macos15.0" \
        -module-cache-path "$dist/module-cache" -parse-as-library -O -whole-module-optimization -D LAUNCH_CHECKS \
        "$root"/Sources/*.swift "$root/Tests/PerformanceChecks.swift" -o "$dist/PerformanceChecks"
    "$dist/PerformanceChecks" -IconStyle 7 -EditorIconStyle -1 | tee "$dist/performance.csv"
    exit 0
fi
xcrun swift -swift-version 6 -module-cache-path "$dist/module-cache" "$root/Tests/Localizations.swift"
{ cat "$root/Sources/RetinaScale.swift"; echo; cat "$root/Tests/RetinaChecks.swift"; } |
    xcrun swift -swift-version 6 -module-cache-path "$dist/module-cache" -
xcrun swiftc -import-objc-header "$root/ShareYBridge.h" -swift-version 6 -warnings-as-errors -sdk "$sdk" -target "$(uname -m)-apple-macos15.0" \
    -module-cache-path "$dist/module-cache" -parse-as-library \
    "$root/Sources/Preferences.swift" "$root/Sources/CaptureGeometry.swift" "$root/Sources/ScreenCapture.swift" \
    "$root/Sources/CaptureFiles.swift" "$root/Sources/GIFExport.swift" "$root/Sources/MovieTools.swift" "$root/Sources/RecordingJournal.swift" "$root/Sources/SourceRender.swift" \
    "$root"/Tests/{CaptureChecks,MediaChecks}.swift -o "$dist/CaptureChecks"
"$dist/CaptureChecks" "$root/../shared/tests/windows-settings.ini"
xcrun swiftc -import-objc-header "$root/ShareYBridge.h" -swift-version 6 -warnings-as-errors -sdk "$sdk" -target "$(uname -m)-apple-macos15.0" \
    -module-cache-path "$dist/module-cache" -parse-as-library -D LAUNCH_CHECKS \
    "$root"/Sources/*.swift "$root/Tests/LaunchChecks.swift" "$root/Tests/RegionChecks.swift" "$root/Tests/ToolChecks.swift" "$root/Tests/FeatureChecks.swift" -o "$dist/LaunchChecks"
"$dist/LaunchChecks" -AppleShowScrollBars Always -StartInMenuBar NO -IconStyle 0 -SystemSidebar NO -UnifiedHeader NO
preview="${SHAREY_CHECK_IMAGE:-}"
if [[ -n "${SHAREY_CHECK_IMAGE:-}" ]]; then export SHAREY_CHECK_IMAGE="$SHAREY_CHECK_IMAGE.apple.png"; fi
"$dist/LaunchChecks" -AppleShowScrollBars WhenScrolling -StartInMenuBar YES -IconStyle 2 -SystemSidebar YES -UnifiedHeader YES -CheckClipboardTimer YES -ShowPreview YES

if [[ "${SHAREY_STRESS:-0}" == 1 ]]; then
    for pack in 1 4 5 6 7; do
        echo "Stress: IconStyle $pack"
        if [[ -n "$preview" ]]; then export SHAREY_CHECK_IMAGE="$preview.pack-$pack.png"; fi
        "$dist/LaunchChecks" -StartInMenuBar NO -IconStyle "$pack" -SystemSidebar "$((pack % 2))" -SidebarIconSize 24
    done
fi
