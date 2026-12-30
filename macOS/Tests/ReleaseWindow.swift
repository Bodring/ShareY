// Smoke-test an already verified app on an isolated, hosted macOS runner.
import AppKit
import Foundation

guard ProcessInfo.processInfo.environment["GITHUB_ACTIONS"] == "true",
      ProcessInfo.processInfo.environment["RUNNER_ENVIRONMENT"] == "github-hosted",
      CommandLine.arguments.count == 4 else { fatalError("Run in distribution CI") }
let app = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
let appearance = CommandLine.arguments[2]
let output = URL(fileURLWithPath: CommandLine.arguments[3])
let process = Process()
process.executableURL = app.appendingPathComponent("Contents/MacOS/ShareY")
process.arguments = ["-AppleLanguages", "(en)", "-AppleLocale", "en_US", "-AppleInterfaceStyle", appearance]
try process.run()
let pid = process.processIdentifier

func appWindow() -> CGWindowID? {
    guard let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements],
                                                   kCGNullWindowID) as? [[String: Any]] else { return nil }
    for win in windows {
        guard win[kCGWindowOwnerPID as String] as? Int32 == pid,
              win[kCGWindowLayer as String] as? Int == 0,
              let bounds = win[kCGWindowBounds as String] as? [String: Any],
              let width = bounds["Width"] as? Double, width >= 580,
              let height = bounds["Height"] as? Double, height >= 380,
              let id = win[kCGWindowNumber as String] as? CGWindowID, id != 0 else { continue }
        print("ShareY window \(Int(width)) × \(Int(height))")
        return id
    }
    return nil
}

let deadline = Date().addingTimeInterval(30)
var window: CGWindowID?
while process.isRunning && window == nil && Date() < deadline {
    Thread.sleep(forTimeInterval: 0.5)
    window = appWindow()
}
guard process.isRunning, let id = window else { fatalError("ShareY window did not appear") }
Thread.sleep(forTimeInterval: 2)
guard process.isRunning, id == appWindow() else { fatalError("ShareY window did not persist") }
// Optional image for review. Never fall back to capturing the whole desktop.
if CGPreflightScreenCaptureAccess() {
    let snapshot = Process()
    snapshot.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
    snapshot.arguments = ["-x", "-o", "-l", String(id), output.path]
    try snapshot.run()
    snapshot.waitUntilExit()
    print("Window screenshot status \(snapshot.terminationStatus)")
} else {
    print("Screen recording unavailable. Skipping optional image.")
}
guard process.isRunning else { fatalError("ShareY exited early") }
if let running = NSRunningApplication(processIdentifier: pid) {
    _ = running.terminate()
}
let end = Date().addingTimeInterval(10)
while process.isRunning && Date() < end { Thread.sleep(forTimeInterval: 0.1) }
guard !process.isRunning, process.terminationStatus == 0 else { fatalError("ShareY did not quit cleanly") }
print("ShareY 1.0.0 started and closed successfully")
