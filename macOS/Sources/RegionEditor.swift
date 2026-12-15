import AppKit

// Both the frame and the annotations stay in the original image's pixel space.
// The floating controls are sibling views, never part of the exported bitmap.
final class RegionEditor: NSWindow, NSWindowDelegate {
    static func repeatBox(on display:CGDirectDisplayID, image:CGImage) -> CGRect? {
        guard let last = previous, last.display == display, last.width == image.width,
              last.height == image.height else { return nil }
        let box = last.box.integral
        return CGRect(x:box.minX,y:CGFloat(image.height)-box.maxY,width:box.width,height:box.height)
    }

    private static var previous: (display: CGDirectDisplayID, width: Int, height: Int, box: CGRect)?
    private let display: CGDirectDisplayID?
    private let dimensions: (width: Int, height: Int)
    let canvas: MarkCanvas
    let bar: CaptureBar
    private var completion: ((CGImage?) -> Void)?
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { true }

    init(image: CGImage, screen: NSScreen, preferences: Preferences, forceEdit: Bool, targets: [CGRect]) {
        display = ScreenCapture.displayID(for: screen)
        dimensions = (image.width,image.height)
        canvas = MarkCanvas(image)
        bar = CaptureBar(canvas: canvas, scale: preferences[EXPORT_SCALE])
        super.init(contentRect: screen.frame, styleMask: [.borderless], backing: .buffered, defer: false)
        setFrame(screen.frame, display: false)
        isReleasedWhenClosed = false
        isRestorable = false
        isMovable = false
        hasShadow = false
        level = .statusBar
        collectionBehavior = [.moveToActiveSpace, .fullScreenAuxiliary]
        delegate = self
        let root = NSView(frame: CGRect(origin: .zero, size: screen.frame.size))
        contentView = root
        canvas.frame = root.bounds
        canvas.autoresizingMask = [.width, .height]
        acceptsMouseMovedEvents = true
        if let last = Self.previous, last.display == display, last.width == image.width, last.height == image.height {
            canvas.previousRegion = last.box
        }
        canvas.isCapture = true
        canvas.frameRatio = preferences[FRAME_RATIO]
        canvas.magnifier = preferences[MAGNIFIER] == 1
        canvas.quick = !forceEdit && preferences[QUICK] == 1
        canvas.targets = targets
        root.addSubview(canvas)
        root.addSubview(bar)
        bar.arrange(in: root.bounds, top: max(18, screen.safeAreaInsets.top + 8))
        bar.onAccept = { [weak self] in self?.accept() }
        bar.onCancel = { [weak self] in self?.close() }
        bar.select(bar.visibleTools.first(where: \.crops) ?? .regionRectangle)
    }

    func edit() async -> CGImage? {
        await withCheckedContinuation { continuation in
            completion = { continuation.resume(returning: $0) }
            NSApp.activate()
            makeKeyAndOrderFront(nil)
            makeFirstResponder(canvas)
        }
    }

    override func performClose(_ sender: Any?) { close() }
    override func cancelOperation(_ sender: Any?) { close() }
    func windowWillClose(_ notification: Notification) {
        contentView = nil
        ShareIcons.clearCache()
        completion?(nil)
        completion = nil
    }

    private func accept() {
        guard canvas.canExport else { NSSound.beep(); return }
        do {
            let image = try canvas.result()
            if let display, let box = canvas.selectedRegion, canvas.marks.contains(where: { $0.tool == .regionRectangle }) {
                Self.previous = (display, dimensions.width, dimensions.height, box)
            } else { Self.previous = nil }
            completion?(image)
            completion = nil
            close()
        } catch { presentError(error) }
    }
}
