import AppKit

// Release-mode benchmark, isolated from the user's settings. No real screen capture or export.
@main
enum MemoryChecks {
    @MainActor
    static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let delegate = ShareYApp()
        app.delegate = delegate
        Task { @MainActor in
            do {
                try await measure(app: app, delegate: delegate)
                app.terminate(nil)
            } catch {
                print("Benchmark failed: \(error)")
                exit(1)
            }
        }
        withExtendedLifetime(delegate) { app.run() }
    }

    @MainActor
    static func sample(_ phase: String) throws {
        var info = task_vm_info_data_t()
        var count = mach_msg_type_number_t(MemoryLayout.size(ofValue: info) / MemoryLayout<integer_t>.size)
        let status = withUnsafeMutablePointer(to: &info) { pointer in
            pointer.withMemoryRebound(to: integer_t.self, capacity: Int(count)) {
                task_info(mach_task_self_, task_flavor_t(TASK_VM_INFO), $0, &count)
            }
        }
        guard status == KERN_SUCCESS else { throw CocoaError(.fileReadUnknown) }
        print("\(phase),\(info.resident_size),\(info.phys_footprint),\(info.resident_size_peak)")
    }

    @MainActor
    static func measure(app: NSApplication, delegate: ShareYApp) async throws {
        print("stage,rss_bytes,physical_footprint_bytes,peak_rss_bytes")
        for i in 1...10 {
            try await Task.sleep(for: .seconds(1))
            if i >= 8 { try sample("tray_\(i)s") }
        }
        for i in 1...10 {
            _ = delegate.applicationShouldHandleReopen(app, hasVisibleWindows: false)
            try await Task.sleep(for: .milliseconds(i == 1 ? 900 : 120))
            if i == 1 { try sample("main_window") }
            guard let window = app.windows.first(where: { $0 is ControlWindow && $0.isVisible }) else {
                throw CocoaError(.fileReadUnknown)
            }
            window.close()
            try await Task.sleep(for: .milliseconds(90))
        }
        try await Task.sleep(for: .seconds(1))
        try sample("after_10_closes")
        guard let screen = NSScreen.main else { throw CaptureFailure.displayUnavailable }
        for i in 1...5 {
            try autoreleasepool {
                guard let buffer = CGContext(data: nil, width: 3840, height: 2160, bitsPerComponent: 8, bytesPerRow: 0,
                                             space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
                else { throw CaptureFailure.pngEncoding }
                buffer.setFillColor(CGColor(gray: 0.65, alpha: 1))
                buffer.fill(CGRect(x: 0, y: 0, width: 3840, height: 2160))
                let editor = RegionEditor(image: buffer.makeImage()!, screen: screen, preferences: Preferences(),
                                          forceEdit: true, targets: [])
                let points = [CGPoint(x: 100, y: 80), CGPoint(x: 2020, y: 1160)]
                editor.canvas.append(Mark(tool: .regionRectangle, points: points, color: .red, width: 4))
                editor.canvas.append(Mark(tool: .arrow, points: points, color: .red, width: 4))
                editor.bar.select(.emoji)
                editor.bar.select(.text)
                let crop = try editor.canvas.result()
                _ = try CaptureFiles.encodePNG(crop)
                if i == 1 { try sample("synthetic_4k_to_png") }
                editor.close()
            }
            try await Task.sleep(for: .milliseconds(150))
        }
        try await Task.sleep(for: .seconds(2))
        try sample("after_5_exports")

        if ProcessInfo.processInfo.environment["SHAREY_RESIZE_CHECK"] == "1" {
            _ = delegate.applicationShouldHandleReopen(app, hasVisibleWindows:false)
            try await Task.sleep(for:.milliseconds(350))
            guard let window = app.windows.compactMap({ $0 as? ControlWindow }).first(where: \.isVisible) else {
                throw CocoaError(.fileReadUnknown)
            }
            let original = window.frame
            defer {
                window.setFrame(original, display:false)
                window.close()
            }
            for pass in 1...3 {
                let start = clock()
                for step in 0..<30 {
                    let width = 860 + abs(step - 15) * 24
                    window.setContentSize(CGSize(width:width,height:690))
                    window.contentView?.layoutSubtreeIfNeeded()
                    try await Task.sleep(for:.milliseconds(24))
                }
                let ms = Double(clock() - start) * 1000 / Double(CLOCKS_PER_SEC)
                FileHandle.standardError.write(Data("Resize \(pass) CPU ms: \(Int(ms))\n".utf8))
                try sample("resize_\(pass)")
            }
        }
    }
}
