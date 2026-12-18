import AppKit

@main
enum LaunchChecks {
    static let stress = ProcessInfo.processInfo.environment["SHAREY_STRESS"] == "1"

    @MainActor
    static func main() {
        // Use a process-local fixture so the tests never change the user's timer.
        let defaults = UserDefaults.standard
        if defaults.bool(forKey: "CheckClipboardTimer") {
            defaults.register(defaults: ["Lite": ["Copy": 1, "ClearClipboard": 1, "ClipboardSeconds": 30]])
            precondition(Preferences().clipboardTimeout == .seconds(30))
        }
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let delegate = ShareYApp()
        app.delegate = delegate
        Task { @MainActor in
            do { try await check(app: app, delegate: delegate) }
            catch {
                print("Launch checks failed: \(error)")
                exit(1)
            }
            app.terminate(nil)
        }
        withExtendedLifetime(delegate) { app.run() }
    }

    @MainActor
    static func checkClipboard(_ image: CGImage) async throws {
        let png = try CaptureFiles.encodePNG(image)
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        let initial = board.changeCount
        try OcrClipboard.write("OCR", expected: initial, to: board)
        let sequence = board.changeCount
        board.clearContents()
        precondition(board.setString("newer", forType: .string))
        do {
            try OcrClipboard.write("stale", expected: sequence, to: board)
            preconditionFailure("Replaced newer clipboard contents")
        } catch CaptureFailure.clipboardChanged {}
        precondition(board.string(forType: .string) == "newer")
        let clipboard = ScreenshotClipboard()
        let delay = Duration.milliseconds(60)
        func copy(_ timeout: Duration?) async throws {
            let transfer = clipboard.begin(to: board) { image }
            let revision = board.changeCount
            let result = try await clipboard.finish(transfer, timeout: timeout)
            precondition(result.copied && result.png == png && board.changeCount == revision)
            precondition(board.data(forType: .png) == png)
        }
        func waitPastShortDelay() async throws {
            try await Task.sleep(for: .milliseconds(180))
        }
        func checkExpiration(after timeout: Duration, within limit: Duration) async throws {
            // A sleeping observer can resume after the timer, even if it requested
            // an earlier wake-up. Check the PNG and time at the actual clear.
            var clearedAfter: Duration?
            let start = ContinuousClock.now
            clipboard.willClearForTesting = {
                let elapsed = start.duration(to: .now)
                precondition(board.data(forType: .png) == png, "PNG missing before expiry at \(elapsed)")
                precondition(elapsed >= timeout && elapsed <= limit,
                             "Clipboard expiry at \(elapsed), expected \(timeout) to \(limit)")
                clearedAfter = elapsed
            }
            defer { clipboard.willClearForTesting = nil }
            try await copy(timeout)
            let revision = board.changeCount
            try await Task.sleep(until: start + timeout, tolerance: .zero, clock: .continuous)
            while clearedAfter == nil && ContinuousClock.now < start + limit {
                try await Task.sleep(for: .milliseconds(10))
            }
            guard let elapsed = clearedAfter else {
                preconditionFailure("Clipboard timer did not fire within \(limit), revision \(revision) -> \(board.changeCount)")
            }
            precondition(board.changeCount != revision && (board.types?.isEmpty ?? true),
                         "Clipboard not empty after expiry at \(elapsed)")
            print("Private clipboard PNG intact until expiry at \(elapsed) (timeout \(timeout)).")
        }

        // Request the PNG before the producer has even finished preparing it.
        let early = clipboard.begin(to: board) {
            Thread.sleep(forTimeInterval: 0.025)
            return image
        }
        let published = board.changeCount
        precondition(board.types?.contains(.png) == true && board.data(forType: .png) == png)
        let first = try await clipboard.finish(early, timeout: nil)
        precondition(first.copied && first.png == png && board.changeCount == published)
        var prefs = Preferences()
        prefs[EXPORT_SCALE] = 200
        let settings = prefs
        let scaled = clipboard.begin(to: board) {
            try CaptureFiles.scaled(image, preferences:settings, region:true)
        }
        let pasted = board.data(forType:.png)
        let enlarged = try await clipboard.finish(scaled, timeout:nil)
        precondition(enlarged.copied && enlarged.image.width == image.width * 2 && pasted == enlarged.png && pasted != png)
        let stale = clipboard.begin(to: board) { image }
        board.clearContents()
        precondition(board.setString("fresh text", forType: .string))
        let superseded = try await clipboard.finish(stale, timeout: delay)
        precondition(!superseded.copied && board.string(forType: .string) == "fresh text")
        let old = clipboard.begin(to: board) { image }
        let next = clipboard.begin(to: board) { enlarged.image }
        let latest = try await clipboard.finish(next, timeout:nil)
        let late = try await clipboard.finish(old, timeout:delay)
        precondition(latest.copied && !late.copied && board.data(forType:.png) == enlarged.png)
        let failed = clipboard.begin(to: board) { throw CaptureFailure.pngEncoding }
        do {
            _ = try await clipboard.finish(failed, timeout: nil)
            preconditionFailure("Unexpected PNG after failed export")
        } catch CaptureFailure.pngEncoding {}
        precondition(board.types?.isEmpty ?? true)
        try await copy(nil)
        try await waitPastShortDelay()
        precondition(board.data(forType: .png) == png)
        try await checkExpiration(after: delay, within: .seconds(2))
        try await copy(delay)
        board.clearContents()
        precondition(board.setString("Новый текст", forType: .string))
        try await waitPastShortDelay()
        precondition(board.string(forType: .string) == "Новый текст")
        try await copy(delay)
        board.clearContents()
        precondition(board.setData(png, forType: .png))
        try await waitPastShortDelay()
        precondition(board.data(forType: .png) == png, "Another copy of the same PNG must survive")
        try await copy(delay)
        clipboard.cancel()
        try await waitPastShortDelay()
        precondition(board.data(forType: .png) == png)
        for _ in 0..<50 { try await copy(delay) }
        try await copy(.seconds(1))
        try await waitPastShortDelay()
        precondition(board.data(forType: .png) == png)
        try await checkExpiration(after: delay, within: .seconds(2))
        if ProcessInfo.processInfo.environment["SHAREY_CHECK_TIMEOUT"] == "1",
           UserDefaults.standard.bool(forKey: "CheckClipboardTimer") {
            guard let timeout = Preferences().clipboardTimeout, timeout == .seconds(30) else {
                preconditionFailure("Expected the 30-second clipboard timer")
            }
            try await checkExpiration(after: timeout, within: .seconds(35))
        }
        print("Private clipboard: immediate paste, scaling, newer text/image, failure, expiration and rapid copies passed.")
    }

    @MainActor
    static func checkEditorLoad(_ image: CGImage) throws {
        let canvas = MarkCanvas(image)
        canvas.styleStore = nil
        let tools: [Tool] = [.line,.rectangle,.arrow,.ellipse,.freehand,.highlight,.text,.step]
        for i in 0..<MAX_MARKS {
            let point = CGPoint(x: (i*43)%185, y: (i*71)%112)
            let end = CGPoint(x:point.x+36,y:point.y+28)
            var mark = Mark(tool:tools[i%tools.count],points:[point,end],color:.red,width:2,text:"Аa\(i)")
            mark.rotation = CGFloat(i%72) * .pi / 36
            canvas.append(mark)
        }
        precondition(canvas.marks.count == MAX_MARKS)
        let initial = try CaptureFiles.encodePNG(canvas.result())
        for _ in 0..<8 {
            for _ in 0...MARK_HISTORY { canvas.undoMark() }
            precondition(canvas.marks.count == MAX_MARKS - MARK_HISTORY)
            for _ in 0...MARK_HISTORY { canvas.redoMark() }
            let repeated = try CaptureFiles.encodePNG(canvas.result())
            precondition(canvas.marks.count == MAX_MARKS && initial == repeated)
        }
        canvas.undoMark()
        canvas.append(Mark(tool:.regionRectangle,points:[CGPoint(x:10,y:10),CGPoint(x:210,y:110)],color:.blue,width:1))
        canvas.redoMark()
        let cropped = try canvas.result()
        precondition(cropped.width == 200 && cropped.height == 100)
        print("Stress: \(MAX_MARKS) objects, 8 full undo/redo rounds, identical PNGs, new history branch passed.")
    }

    @MainActor
    static func checkHeader(_ window: ControlWindow) {
        guard let view = window.contentView else { preconditionFailure() }
        var right: CGFloat = 0
        for kind in [NSWindow.ButtonType.closeButton,.miniaturizeButton,.zoomButton] {
            guard let button = window.standardWindowButton(kind) else { preconditionFailure() }
            let frame = button.convert(button.bounds,to:view)
            let y = view.isFlipped ? frame.midY : view.bounds.height-frame.midY
            precondition(!button.isHidden && frame.minX > right && abs(y-window.state.headerHeight/2) <= 1,
                         "System button at \(frame) is outside header alignment")
            right = frame.maxX
        }
        precondition(right + 8 <= window.state.headerLeading)
    }

    @MainActor
    static func checkMinimumSize(_ window: ControlWindow) async throws {
        let original = window.frame
        let page = window.state.page
        defer {
            window.state.go(page)
            window.setFrame(original,display:true)
        }
        // A 2560 x 1440 desktop at 1x and a 5120 x 2880 desktop at 2x
        // both provide the same logical layout space (minus system chrome).
        for available in [CGSize(width:2560,height:1410), CGSize(width:1440,height:806),
                          CGSize(width:1280,height:680), CGSize(width:640,height:480)] {
            let minimum = ControlWindow.minimumContentSize(for:available)
            precondition(minimum == CGSize(width:min(700,available.width),height:min(520,available.height)))
            let screen = CGRect(origin:CGPoint(x:-available.width,y:50),size:available)
            let stale = CGRect(x:-100,y:60,width:295,height:305)
            let repaired = ControlWindow.fittingFrame(stale,in:screen,minimum:minimum)
            precondition(screen.contains(repaired) && repaired.size == minimum)
            precondition(ControlWindow.fittingFrame(repaired,in:screen,minimum:minimum) == repaired)
        }

        guard let screen = window.screen else { preconditionFailure("Missing window screen") }
        let minimum = ControlWindow.minimumContentSize(for:screen.visibleFrame.size)
        for section in [SectionID.capture,.general] {
            window.state.go(section)
            try await Task.sleep(for:.milliseconds(150))
            // Wait for the hosting view's first layout. This used to reset
            // the window minimum to zero even when init set it correctly.
            precondition(window.contentMinSize == minimum, "Lost minimum on \(section): \(window.contentMinSize)")
            if section == .capture {
                window.setContentSize(CGSize(width:324,height:305))
            } else {
                var target = window.frame
                target.size = CGSize(width:295,height:305)
                window.setFrame(target,display:true)
            }
            try await Task.sleep(for:.milliseconds(100))
            let actual = window.contentView!.bounds.size
            precondition(actual == minimum, "Unexpected minimum on \(section): \(actual) != \(minimum)")
        }
        window.setContentSize(CGSize(width:860,height:560))
        precondition(window.contentView!.bounds.width == 860)
        print("Minimum after first layout, 324/295 pt shrink attempts, settings and normal resize passed: \(minimum)")
    }

    @MainActor
    static func checkPageWidth(_ window: ControlWindow) async throws {
        guard let view = window.contentView else { preconditionFailure() }
        let original = window.frame
        let model = window.state
        let prefs = model.preferences
        defer {
            model.preferences = prefs
            model.files = []
            model.collapsed = false
            model.expandNarrow = false
            model.go(.capture)
            window.setFrame(original,display:true)
        }
        model.preferences[HISTORY_ON] = 1
        model.files = (1...5).map { URL(fileURLWithPath:"/Example/ShareY-\($0).png") }
        for size in [CGSize(width:1240,height:805), CGSize(width:860,height:560), CGSize(width:700,height:520), CGSize(width:710,height:560)] {
            model.expandNarrow = size.width == 710
            window.setContentSize(size)
            var settingsEdge: Int?
            let pages = stress ? SectionID.allCases : [.capture,.record,.appearance,.video,.gallery,.toolbar,.after,.region,.keys]
            for page in pages {
                model.go(page)
                model.hasAccess = true
                model.status = "Готов к захвату"
                model.conflicts = []
                try await Task.sleep(for:.milliseconds(stress ? 80 : 170))
                view.layoutSubtreeIfNeeded()
                checkHeader(window)
                let bitmap = view.bitmapImageRepForCachingDisplay(in:view.bounds)!
                view.cacheDisplay(in:view.bounds,to:bitmap)
                if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"] {
                    try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".\(page)-\(Int(size.width)).png"))
                }
                precondition(model.page == page)
                if ![SectionID.capture,.record,.appearance,.video].contains(page) { continue }
                let scale = CGFloat(bitmap.pixelsWide) / view.bounds.width
                if page == .capture {
                    let x = bitmap.pixelsWide / 2
                    let boundary = Int(model.headerHeight * scale)
                    let body = bitmap.colorAt(x: x, y: boundary + Int(5 * scale))!
                    let continuous = ((boundary - Int(5 * scale))...(boundary + Int(4 * scale))).allSatisfy {
                        bitmap.colorAt(x: x, y: $0) == body
                    }
                    precondition(continuous == UserDefaults.standard.bool(forKey: "UnifiedHeader"),
                                 "Unexpected titlebar separation at width \(size.width)")
                }
                let y = Int((page == .appearance || page == .video ? 169 : 145) * scale)
                func pixel(_ inset: Int) -> NSColor? {
                    bitmap.colorAt(x:bitmap.pixelsWide-1-Int(CGFloat(inset)*scale),y:y)
                }
                let edge = (19...Int(view.bounds.width/3)).first { pixel($0) != pixel(18) }
                print("Right margin \(page), \(size.width): \(edge ?? -1)")
                if page == .capture || page == .record {
                    let system = UserDefaults.standard.bool(forKey:"SystemSidebar")
                    let layout = syWorkspaceLayout(Int32(view.bounds.width),system ? 254 : 232,0,model.expandNarrow ? 1 : 0)
                    precondition(abs((edge ?? -1)-Int(layout.inset)) <= 1, "Unexpected right margin \(String(describing:edge)) on \(page)")
                } else {
                    if let settingsEdge { precondition(edge == settingsEdge, "Settings shift with scrollbar") }
                    settingsEdge = edge
                }
            }
        }
    }

    @MainActor
    static func check(app: NSApplication, delegate: ShareYApp) async throws {
        for _ in 0..<100 where delegate.menu.items.isEmpty {
            try await Task.sleep(for: .milliseconds(25))
        }
        precondition(!delegate.menu.items.isEmpty, "AppKit startup timed out")
        try await Task.sleep(for: .milliseconds(120))
        let quiet = UserDefaults.standard.bool(forKey: ControlWindow.startHiddenKey)
        let windows = { app.windows.compactMap { $0 as? ControlWindow } }
        precondition(windows().filter(\.isVisible).count == (quiet ? 0 : 1), "Startup mode \(quiet) failed")
        let cycles = stress ? 20 : 10
        for cycle in 0..<cycles {
            _ = delegate.applicationShouldHandleReopen(app, hasVisibleWindows: false)
            _ = delegate.applicationShouldHandleReopen(app, hasVisibleWindows: true)
            precondition(windows().filter(\.isVisible).count == 1)
            let window = windows().first(where: \.isVisible)!
            window.contentView?.layoutSubtreeIfNeeded()
            if cycle == 0 {
                // The signed app may own the real global bindings during a local test.
                // Use deterministic example state for screenshots and never load recent files.
                window.update(busy: false, recording: false, stopping: false, canReadText: false,
                              unavailable: [], hasAccess: true, requested: false, message: nil, files: [], gif: false)
                try await Task.sleep(for: .milliseconds(100))
            }
            if cycle == 0, let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"], let view = window.contentView,
               let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds) {
                view.cacheDisplay(in: view.bounds, to: bitmap)
                try bitmap.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: path))
                if let frame = view.superview, let full = frame.bitmapImageRepForCachingDisplay(in:frame.bounds) {
                    frame.cacheDisplay(in:frame.bounds,to:full)
                    try full.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".native.png"))
                }
                window.state.go(.appearance)
                try await Task.sleep(for:.milliseconds(250))
                view.layoutSubtreeIfNeeded()
                view.cacheDisplay(in:view.bounds,to:bitmap)
                try bitmap.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path+".packs.png"))
                window.state.go(.capture)
                try await Task.sleep(for:.milliseconds(150))
            }
            if cycle == 0 {
                try await checkMinimumSize(window)
                try await checkPageWidth(window)
            }
            if cycle == 0, let view = window.contentView {
                func clickBlank() {
                    let point = CGPoint(x: view.bounds.maxX - 24, y: 27)
                    for type in [NSEvent.EventType.leftMouseUp, .leftMouseDown] {
                        let click = NSEvent.mouseEvent(with: type, location: point, modifierFlags: [], timestamp: 0,
                            windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
                        if type == .leftMouseUp { app.postEvent(click, atStart: true) }
                        else { window.sendEvent(click) }
                    }
                }
                try await Task.sleep(for: .milliseconds(150))
                window.makeFirstResponder(nil)
                precondition(!window.state.keyboardNavigation)
                let tab = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                    windowNumber: window.windowNumber, context: nil, characters: "\t", charactersIgnoringModifiers: "\t",
                    isARepeat: false, keyCode: 48)!
                window.sendEvent(tab)
                try await Task.sleep(for: .milliseconds(130))
                precondition(window.state.keyboardNavigation)
                let previous = window.firstResponder
                if let path = ProcessInfo.processInfo.environment["SHAREY_CHECK_IMAGE"],
                   let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds) {
                    view.cacheDisplay(in: view.bounds, to: bitmap)
                    try bitmap.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: path + ".focus.png"))
                }
                clickBlank()
                precondition(!window.state.keyboardNavigation)
                if let previous, previous !== window {
                    precondition(window.firstResponder !== previous, "Keyboard focus remained after a blank click")
                }
                let testField = NSTextField(string: "Tab")
                testField.frame = CGRect(x: 20, y: 30, width: 110, height: 26)
                view.addSubview(testField)
                testField.selectText(nil)
                precondition(window.firstResponder is NSTextView)
                clickBlank()
                precondition(!(window.firstResponder is NSTextView), "Blank click did not clear field focus")
                testField.removeFromSuperview()
            }
            precondition(window.screen != nil && window.frame.height > 300)
            window.performClose(nil)
            precondition(!window.isVisible)
        }
        try await Task.sleep(for: .milliseconds(600))
        let remaining = windows()
        print("Closed windows still in AppKit: \(remaining.count), hosted views: \(remaining.filter { $0.contentView != nil }.count)")
        precondition(remaining.allSatisfy { $0.contentView == nil }, "Closed workspaces are still retained")
        let menu = delegate.menu
        precondition(app.mainMenu?.items.last?.submenu?.items.contains { $0.keyEquivalent == "v" } == true)
        delegate.menuNeedsUpdate(menu)
        precondition(menu.items.first?.title == "Открыть ShareY…")
        precondition(menu.items.contains { $0.title.hasPrefix("Снимок области") && $0.isEnabled })
        let settings = menu.indexOfItem(withTitle: "Настройки…")
        precondition(settings >= 0)
        for _ in 0..<2 {
            menu.performActionForItem(at: settings)
            let window = windows().first(where: \.isVisible)!
            precondition(window.state.page == .general && windows().filter(\.isVisible).count == 1)
            for section in SectionID.allCases where section != .gallery {
                window.state.go(section)
                window.contentView?.layoutSubtreeIfNeeded()
                precondition(window.state.page == section)
            }
            window.state.navigate(backwards: true)
            precondition(window.state.page == .search)
            window.state.navigate(backwards: false)
            precondition(window.state.page == .about)
            window.performClose(nil)
            precondition(!window.isVisible)
        }
        let shortcuts = Hotkey.allCases.map(\.commandID)
        let systemKeys: [[String:Any]] = [
            ["kHISymbolicHotKeyEnabled":true, "kHISymbolicHotKeyCode":NSNumber(value:21), "kHISymbolicHotKeyModifiers":768],
            ["kHISymbolicHotKeyEnabled":false, "kHISymbolicHotKeyCode":NSNumber(value:20), "kHISymbolicHotKeyModifiers":768],
            ["kHISymbolicHotKeyEnabled":true, "kHISymbolicHotKeyCode":NSNumber(value:21), "kHISymbolicHotKeyModifiers":4864],
            ["kHISymbolicHotKeyEnabled":true]
        ]
        precondition(Hotkey.systemBindings(in:systemKeys) == [147])
        print("System hotkeys: detected Shift-Command-4, ignored disabled shortcuts and different modifiers.")
        let shared = (0..<KEY_COUNT).map { syCommand(UInt32($0)) }
        precondition(shortcuts.sorted() == shared.sorted() && Set(shared).count == shared.count)
        precondition(Tool.ordered.count == LB_TOOLS && Tool.ordered.count == Tool.allCases.count)
        precondition(Set(Tool.ordered).count == Tool.allCases.count)
        precondition(Preferences.themes.count == 18)
        let tools = ToolbarOrder("-RegionRectangle,-RegionEllipse,-RegionFreehand,Arrow,Arrow")
        precondition(tools.visible.contains(.regionRectangle) && tools.order.count == LB_TOOLS)
        let ratio = syFitRatio(SYPoint(x: 200, y: 50), SYPoint(x: 31, y: 160), 3)
        precondition(ratio.x == 40 && ratio.y == 140)
        let root = URL.temporaryDirectory.appending(path: "ShareY-launch-\(UUID())")
        defer { try? FileManager.default.removeItem(at: root) }
        let folder = root.appending(path: "2026-12")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let file = folder.appending(path: "fixture.jpg")
        try Data("fixture".utf8).write(to: file)
        let scanned = try await Archive.scan([root, folder])
        precondition(scanned.count == 1 && scanned.first?.kind == 1)
        try await Archive.copy([file], to: root)
        try await Archive.copy([file], to: root)
        let result = try await Archive.scan([root])
        precondition(result.count == 3)

        let older = root.appending(path: "2026-11/fixture.jpg")
        try FileManager.default.createDirectory(at: older.deletingLastPathComponent(), withIntermediateDirectories: true)
        try Data("older".utf8).write(to: older)
        let aliasFolder = root.appending(path: "month-link")
        try FileManager.default.createSymbolicLink(at: aliasFolder, withDestinationURL: folder)
        precondition(Archive.containsFolder(aliasFolder, in: [folder]))
        precondition(!Archive.containsFolder(older.deletingLastPathComponent(), in: [folder]))
        let months = try await Archive.scan([folder, older.deletingLastPathComponent(), aliasFolder, folder])
            .sorted { $0.id < $1.id }
        precondition(months.count == 2)
        let now = Date(timeIntervalSince1970: 1_740_000_000)
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = TimeZone(secondsFromGMT: 0)!
        let start = calendar.startOfDay(for: now)
        let sample = Archive.Entry(url: older, date: start.addingTimeInterval(-6 * 86400))
        let recent = Archive.Filter(query: " JPG  Fixt ", kind: 1, members: [sample.id], days: 7,
                                    ocr: true, now: now, calendar: calendar)
        precondition(recent.includes(sample) && !recent.needsOCR(sample))
        precondition(!recent.includes(.init(url: older, date: sample.date.addingTimeInterval(-1))))
        precondition(!recent.includes(.init(url: older, date: start.addingTimeInterval(86400))))
        precondition(!recent.includes(.init(url: file, date: now)))
        let textFilter = Archive.Filter(query: "CAPTURE  share", kind: 0, members: nil, days: 0, ocr: true)
        precondition(textFilter.needsOCR(sample) && textFilter.matches("Share Y\nCapture"))
        precondition(!textFilter.needsOCR(.init(url: root.appending(path: "clip.mkv"), date: now)))
        precondition(!Archive.Filter(query: "   ", kind: 1, members: nil, days: 0, ocr: true).needsOCR(sample))
        let ocr = Archive.TextSearch()
        let probe = root.appending(path: "OCR-cache.png")
        let entry = Archive.Entry(url: probe, date: .now)
        try Data([1]).write(to: probe)
        let originalMatch = await ocr.matches(entry, filter:textFilter) { _ in "share capture" }
        let cachedMatch = await ocr.matches(entry, filter:textFilter) { _ in preconditionFailure("Repeated OCR") }
        try Data([2,3]).write(to: probe, options:.atomic)
        let replacedMatch = await ocr.matches(entry, filter:textFilter) { _ in "another image" }
        precondition(originalMatch && cachedMatch && !replacedMatch)
        try FileManager.default.removeItem(at:probe)
        let ids = Archive.range(from: months[1].id, to: months[0].id, in: months)
        precondition(ids.count == 2 && Archive.range(from: nil, to: months[0].id, in: months).count == 1)
        let collection = Archive.members([months[0].id], adding: months)
        let query = Archive.Filter(query:"fixture",kind:0,members:nil,days:0,ocr:true)
        let mixed = months + [sample, entry, Archive.Entry(url:root.appending(path:"movie.mp4"),date:now)]
        let plan = try await query.plan(mixed)
        precondition(Array(plan.names) == [0,1,2] && plan.candidates == [3])
        precondition(plan.candidates == mixed.indices.filter { query.needsOCR(mixed[$0]) })
        precondition(collection.count == 2 && Set(collection) == ids)
        let copies = root.appending(path: "copies")
        try FileManager.default.createDirectory(at: copies, withIntermediateDirectories: true)
        try await Archive.copy(months.map(\.url) + [months[0].url], to: copies)
        let exported = try await Archive.scan([copies])
        precondition(Set(exported.map { $0.url.lastPathComponent }) == ["fixture.jpg", "fixture (2).jpg"])
        let contents = try exported.map { try Data(contentsOf: $0.url) }
        precondition(Set(contents) == [Data("fixture".utf8), Data("older".utf8)])
        let originals = try months.map { try Data(contentsOf: $0.url) }
        precondition(Set(originals) == Set(contents))
        try await Archive.copy([older], to: folder)
        let december = try await Archive.scan([folder])
        let decemberContents = try december.map { try Data(contentsOf: $0.url) }
        precondition(december.count == 2 && Set(decemberContents) == Set(originals))
        var destination = Destination()
        destination.kind = .dav
        destination.address = "http://example.org/"
        precondition(destination.endpoint == nil)
        destination.address = "https://example.org/dav/"
        precondition(destination.endpoint != nil)
        let context = CGContext(data: nil, width: 240, height: 160, bitsPerComponent: 8, bytesPerRow: 0,
                                space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        context.setFillColor(CGColor(gray: 1, alpha: 1))
        context.fill(CGRect(x: 0, y: 0, width: 240, height: 160))
        let image = context.makeImage()!
        try await checkFeatures(image,root:root)
        try await checkClipboard(image)
        try await checkRegion()
        if stress { try checkEditorLoad(image) }
        let canvas = MarkCanvas(image)
        let points = [CGPoint(x: 10, y: 20), CGPoint(x: 150, y: 110)]
        for tool in Tool.ordered where !tool.crops {
            canvas.append(Mark(tool: tool, points: points, color: .red, width: 4, text: "Пример",
                               picture: NSImage(cgImage: image, size: .zero), source: .zero))
        }
        canvas.append(Mark(tool: .regionRectangle, points: points, color: .red, width: 4))
        let crop = try canvas.result()
        precondition(crop.width == 140 && crop.height == 90)
        canvas.undoMark()
        let restored = try canvas.result()
        precondition(restored.width == 240)
        canvas.redoMark()
        let repeated = try canvas.result()
        precondition(repeated.width == 140)
        let editor = EditorWindow(image: image)
        editor.contentView?.layoutSubtreeIfNeeded()
        precondition(editor.contentView?.subviews.compactMap { $0 as? MarkCanvas }.first?.bounds.width ?? 0 > 100)
        editor.close()
        print("Launch checks passed. Quiet: \(quiet), reopen cycles: \(cycles). Shortcut and tool IDs, crop and undo verified.")
    }
}
