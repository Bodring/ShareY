import AppKit

@MainActor
final class RegionPicker {
    private var panel: SelectionPanel?

    // WindowServer uses top-left points. MarkCanvas uses bottom-left pixels.
    static func targets(on screen: NSScreen, image: CGImage) -> [CGRect] {
        guard let id = ScreenCapture.displayID(for: screen) else { return [] }
        let bounds = CGDisplayBounds(id)
        let x = CGFloat(image.width) / bounds.width
        let y = CGFloat(image.height) / bounds.height
        return windowRects(id).map {
            CGRect(x: $0.minX * x, y: (bounds.height - $0.maxY) * y, width: $0.width * x, height: $0.height * y).integral
        }
    }

    private static func windowRects(_ displayID: CGDirectDisplayID) -> [CGRect] {
        let display = CGDisplayBounds(displayID)
        let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements],
                                                 kCGNullWindowID) as? [[String: Any]] ?? []
        return windows.compactMap { info in
            guard info[kCGWindowLayer as String] as? Int == 0,
                  info[kCGWindowOwnerPID as String] as? Int32 != ProcessInfo.processInfo.processIdentifier,
                  let bounds = info[kCGWindowBounds as String] as? NSDictionary,
                  let frame = CGRect(dictionaryRepresentation: bounds) else { return nil }
            let part = frame.intersection(display)
            guard !part.isEmpty else { return nil }
            return part.offsetBy(dx: -display.minX, dy: -display.minY)
        }
    }

    func cancel() {
        panel?.onCancel?()
    }

    func selectRecording(on screen: NSScreen) async -> CGRect? {
        return await withCheckedContinuation { continuation in
            let panel = SelectionPanel(
                contentRect: screen.frame,
                styleMask: [.borderless, .nonactivatingPanel],
                backing: .buffered,
                defer: false,
                screen: screen
            )
            let view = RegionView(frame: CGRect(origin: .zero, size: screen.frame.size))
            if view.preferences[DETECT] == 1, let displayID = ScreenCapture.displayID(for: screen) {
                view.targets = Self.windowRects(displayID)
            }
            panel.setFrame(screen.frame, display: false)
            panel.contentView = view
            panel.isOpaque = false
            panel.backgroundColor = .clear
            panel.hasShadow = false
            panel.level = .popUpMenu
            panel.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]
            panel.isReleasedWhenClosed = false
            panel.isMovable = false
            panel.hidesOnDeactivate = false
            self.panel = panel

            let finish: (CGRect?) -> Void = { [weak self, weak panel, weak view] region in
                guard let view, view.finish != nil else { return }
                view.finish = nil
                panel?.orderOut(nil)
                self?.panel = nil
                continuation.resume(returning: region)
            }
            view.finish = finish
            panel.onCancel = { finish(nil) }
            panel.makeKeyAndOrderFront(nil)
            if !panel.makeFirstResponder(view) {
                finish(nil)
            }
        }
    }
}

private final class SelectionPanel: NSPanel {
    var onCancel: (() -> Void)?
    override var canBecomeKey: Bool { true }

    override func cancelOperation(_ sender: Any?) {
        onCancel?()
    }

    override func resignKey() {
        super.resignKey()
        onCancel?()
    }
}

private final class RegionView: NSView {
    let preferences = Preferences()
    var targets: [CGRect] = []
    private var cursor = CGPoint.zero
    var finish: ((CGRect?) -> Void)?
    private var start: CGPoint?
    private var selection: CGRect?

    override var isFlipped: Bool { true }
    override var acceptsFirstResponder: Bool { true }

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    override func resetCursorRects() {
        addCursorRect(bounds, cursor: .crosshair)
    }

    override func mouseDown(with event: NSEvent) {
        start = convert(event.locationInWindow, from: nil)
        needsDisplay = true
    }

    private func region(from start: CGPoint, event: NSEvent) -> CGRect {
        let p = convert(event.locationInWindow, from: nil)
        let end = SYPoint(x: Int32(max(0, min(bounds.width, p.x))), y: Int32(max(0, min(bounds.height, p.y))))
        let origin = SYPoint(x: Int32(start.x), y: Int32(start.y))
        let ratio = event.modifierFlags.contains(.shift) ? 1 : preferences[FRAME_RATIO]
        let point = syFitRatio(origin, end, Int32(ratio))
        return CaptureGeometry.region(from: CGPoint(x: Int(origin.x), y: Int(origin.y)),
                                      to: CGPoint(x: Int(point.x), y: Int(point.y)), in: bounds)
    }

    override func mouseDragged(with event: NSEvent) {
        guard let start else { return }
        let next = region(from: start, event: event)
        let previous = selection ?? .null
        selection = next
        let oldCursor = cursor
        cursor = convert(event.locationInWindow, from: nil)
        setNeedsDisplay(previous.union(next).insetBy(dx: -2, dy: -2))
        for p in [oldCursor, cursor] {
            setNeedsDisplay(CGRect(x: p.x - 170, y: p.y - 165, width: 340, height: 330))
        }
    }

    override func mouseUp(with event: NSEvent) {
        guard let start else { return }
        let region = region(from: start, event: event)
        if region.width >= 2, region.height >= 2 {
            finish?(region)
        } else if let target = targets.first(where: { $0.contains(start) }),
                  hypot(event.locationInWindow.x - start.x, bounds.height - event.locationInWindow.y - start.y) < 3 {
            finish?(target)
        } else {
            self.start = nil
            selection = nil
            needsDisplay = true
        }
    }

    override func rightMouseDown(with event: NSEvent) {
        finish?(nil)
    }

    override func keyDown(with event: NSEvent) {
        if event.keyCode == 49 {
            finish?(bounds)
        } else if event.keyCode == 53 {
            finish?(nil)
        } else {
            super.keyDown(with: event)
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        let mask = NSBezierPath(rect: bounds)
        if let selection { mask.appendRect(selection) }
        mask.windingRule = .evenOdd
        NSColor.clear.setFill()
        dirtyRect.fill(using: .copy)
        NSColor.black.withAlphaComponent(0.28).setFill()
        mask.fill()
        guard let selection, !selection.isEmpty else {
            if start != nil { return }
            let tip = "Выделите область   ·   Пробел — весь монитор   ·   Esc — отмена"
            let line = NSAttributedString(string: tip, attributes: [.font: NSFont.systemFont(ofSize: 14, weight: .medium),
                                                                     .foregroundColor: NSColor.white])
            let frame = CGRect(x: bounds.midX - line.size().width / 2, y: 58, width: line.size().width, height: line.size().height)
            NSColor.black.withAlphaComponent(0.75).setFill()
            NSBezierPath(roundedRect: frame.insetBy(dx: -16, dy: -10), xRadius: 12, yRadius: 12).fill()
            line.draw(in: frame)
            return
        }
        NSColor.white.setStroke()
        let outline = NSBezierPath(rect: selection.insetBy(dx: 0.5, dy: 0.5))
        outline.lineWidth = 1
        outline.stroke()
        let factor = window?.backingScaleFactor ?? 1
        let size = CaptureGeometry.pixelSize(for: selection.size, scale: factor)
        let x = cursor.x > bounds.width - 156 ? cursor.x - 146 : cursor.x + 14
        let y = cursor.y > bounds.height - 148 ? cursor.y - 140 : cursor.y + 16
        let label = CGRect(x: x, y: y, width: 132, height: 24)
        NSColor.black.withAlphaComponent(0.85).setFill()
        NSBezierPath(roundedRect: label, xRadius: 5, yRadius: 5).fill()
        let text = "\(Int(size.width)) × \(Int(size.height)) px" as NSString
        text.draw(at: CGPoint(x: x + 8, y: y + 4), withAttributes: [
            .foregroundColor: NSColor.white, .font: NSFont.monospacedDigitSystemFont(ofSize: 12, weight: .medium)
        ])
    }
}
