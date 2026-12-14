import AppKit
import AVFoundation
import ScreenCaptureKit

@main
enum RecordingChecks {
    @MainActor static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        Task { @MainActor in
            let folder = Bundle.main.bundleURL.deletingLastPathComponent()
            let report: String
            do {
                report = try await run(folder)
            } catch {
                report = "FAIL \(error.localizedDescription)"
            }
            try? (report + "\n").write(to: folder.appending(path: "result.txt"), atomically: true, encoding: .utf8)
            app.terminate(nil)
        }
        app.run()
    }

    @MainActor static func run(_ folder: URL) async throws -> String {
        guard CGPreflightScreenCaptureAccess() else { return "FAIL missing capture permission" }
        let window = NSWindow(contentRect: CGRect(x: 40, y: 60, width: 480, height: 270),
                              styleMask: .borderless, backing: .buffered, defer: false)
        window.isOpaque = true
        window.backgroundColor = .systemIndigo
        window.hasShadow = false
        let label = NSTextField(labelWithString: "ShareY")
        label.alignment = .center
        label.textColor = .white
        label.font = .monospacedDigitSystemFont(ofSize: 34, weight: .bold)
        label.frame = CGRect(x: 10, y: 105, width: 460, height: 60)
        window.contentView?.addSubview(label)
        window.orderFrontRegardless()
        defer { window.orderOut(nil) }
        try await Task.sleep(for: .milliseconds(300))
        let content = try await SCShareableContent.currentProcess
        guard let own = content.windows.first(where: {
            $0.windowID == CGWindowID(window.windowNumber) && $0.owningApplication?.processID == getpid()
        }) else { return "FAIL test window unavailable" }
        let filter = SCContentFilter(desktopIndependentWindow: own)
        let url = folder.appending(path: "counter.mp4")
        var outcome: Result<URL, any Error>?
        guard let screen = window.screen, ScreenCapture.displayID(for:screen) != nil else { return "FAIL display missing" }
        let recorder = MovieSession(destination: url, options: RecordingOptions(gif: false, preset: 1, cursor: false)) {
            outcome = $0
        }
        await recorder.start(filter: filter, region: nil)
        let start = ProcessInfo.processInfo.systemUptime
        var pausedFor:Double = 0
        while outcome == nil {
            let elapsed = ProcessInfo.processInfo.systemUptime - start - pausedFor
            if elapsed >= 30 && pausedFor == 0 {
                let beginPause = ProcessInfo.processInfo.systemUptime
                recorder.togglePause()
                for _ in 0..<500 where !recorder.paused && outcome == nil { try await Task.sleep(for:.milliseconds(20)) }
                guard recorder.paused else { return "FAIL pause did not complete" }
                try await Task.sleep(for:.seconds(1))
                recorder.togglePause()
                for _ in 0..<500 where recorder.isStopping && outcome == nil { try await Task.sleep(for:.milliseconds(20)) }
                pausedFor = ProcessInfo.processInfo.systemUptime - beginPause
            }
            if elapsed >= 60 { break }
            label.stringValue = String(format: "ShareY   %05.2f / 60", elapsed)
            if elapsed > 55 { window.backgroundColor = .systemGreen }
            try await Task.sleep(for: .milliseconds(50))
        }
        let stop = ProcessInfo.processInfo.systemUptime
        recorder.stop()
        for _ in 0..<600 where outcome == nil { try await Task.sleep(for: .milliseconds(25)) }
        guard let outcome else { return "FAIL timeout" }
        let delay = ProcessInfo.processInfo.systemUptime - stop
        let asset = AVURLAsset(url: try outcome.get())
        let duration = try await asset.load(.duration).seconds
        let silent = try await asset.loadTracks(withMediaType: .audio).isEmpty
        let generator = AVAssetImageGenerator(asset: asset)
        generator.requestedTimeToleranceBefore = CMTime(seconds: 0.3, preferredTimescale: 600)
        generator.requestedTimeToleranceAfter = generator.requestedTimeToleranceBefore
        let last = try await generator.image(at: CMTime(seconds: 59, preferredTimescale: 600))
        guard pausedFor >= 1, duration >= 59, duration < 60.99, last.actualTime.seconds >= 58.7, silent else { return "FAIL duration \(duration), silent \(silent)" }
        return String(format: "PASS duration %.3f s, save %.3f s, decoded %.3f s, audio off", duration, delay, last.actualTime.seconds)
    }
}
