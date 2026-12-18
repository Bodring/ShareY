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
    private let screenID: CGDirectDisplayID?
    private let retina: RetinaCapture.Source?
    private var preparation: Task<Void,Never>?
    private var pendingAccept: Bool?
    private(set) var restoreFailed = false
    let canvas: MarkCanvas
    let bar: CaptureBar
    private var completion: ((CGImage?) -> Void)?
    private(set) var textOnly = false
    private let exportFilter:Int
    private var remainingScale = 100
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { true }

    init(image: CGImage, screen: NSScreen, preferences: Preferences, forceEdit: Bool, targets: [CGRect],
         isolatedWindow: Bool = false, retina: RetinaCapture.Source? = nil) {
        // A window crop has no stable coordinates on the display.
        self.retina = retina
        screenID = ScreenCapture.displayID(for:screen)
        display = isolatedWindow ? nil : screenID
        exportFilter = preferences[EXPORT_FILTER]
        dimensions = (image.width,image.height)
        canvas = MarkCanvas(image)
        bar = CaptureBar(canvas: canvas)
        super.init(contentRect: screen.frame, styleMask: [.borderless], backing: .buffered, defer: false)
        setFrame(screen.frame, display: false)
        isReleasedWhenClosed = false
        isRestorable = false
        isMovable = false
        hasShadow = false
        if isolatedWindow {
            backgroundColor = .black
            isOpaque = true
            animationBehavior = .none
        }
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
        let defaults = UserDefaults.standard
        canvas.dimming = CGFloat(min(90,max(0,defaults.object(forKey:"SelectionDimming") as? Int ?? 52))) / 100
        if defaults.object(forKey:"AvoidSelection") as? Bool ?? true {
            canvas.cropChanged = { [weak bar] rect in bar?.avoidSelection(rect) }
        }
        canvas.frameRatio = preferences[FRAME_RATIO]
        canvas.magnifier = preferences[MAGNIFIER] == 1
        canvas.loupe = CaptureLoupe(size: UserDefaults.standard.integer(forKey: "LoupeSize"),
                                    gridVisible: UserDefaults.standard.object(forKey: "LoupeGrid") as? Bool ?? true)
        canvas.quick = !forceEdit && preferences[QUICK] == 1
        canvas.targets = targets
        root.addSubview(canvas)
        root.addSubview(bar)
        bar.arrange(in: root.bounds, top: max(18, screen.safeAreaInsets.top + 8))
        bar.onAccept = { [weak self] in self?.accept() }
        canvas.copyRegionText = { [weak self] in self?.accept(text:true) }
        bar.onCancel = { [weak self] in self?.close() }
        bar.select(bar.visibleTools.first(where: \.crops) ?? .regionRectangle)
    }

    func edit(textOnly:Bool = false, onAccept: @escaping (CGImage, Int) -> Void = { _, _ in }) async -> CGImage? {
        self.textOnly = textOnly
        return await withCheckedContinuation { continuation in
            completion = { [weak self] image in
                if let self, !self.textOnly, let image { onAccept(image,self.remainingScale) }
                continuation.resume(returning: image)
            }
            NSApp.activate()
            makeKeyAndOrderFront(nil)
            makeFirstResponder(canvas)
            canvas.updateCapturePointer(at: canvas.convert(mouseLocationOutsideOfEventStream, from: nil))
            if let retina { prepareRetina(retina) }
        }
    }

    private var coversSource: Bool {
        guard let screenID, let screen = NSScreen.screens.first(where:{ ScreenCapture.displayID(for:$0) == screenID })
        else { return false }
        return isVisible && isOpaque && alphaValue == 1 && frame == screen.frame && isOnActiveSpace &&
            level == .statusBar && occlusionState.contains(.visible)
    }

    func displaysChanged() {
        // Attaching or removing our temporary display posts this notification too.
        if retina != nil, let screenID, NSScreen.screens.contains(where:{
            ScreenCapture.displayID(for:$0) == screenID && $0.frame == frame
        }) { return }
        close()
    }

    private func prepareRetina(_ source: RetinaCapture.Source) {
        guard let screenID, let screen, let density = source.density(width:dimensions.width,height:dimensions.height) else {
            bar.showDensity("1:1")
            return
        }
        guard density == 1 else { bar.showDensity("2×"); return }
        let choices = RetinaCapture.choices(on:screen)
        guard let limit = choices.last, limit > 1 else { return }
        bar.showDensity("1× …")
        displayIfNeeded()
        CATransaction.flush()
        preparation = Task { [self] in
            // Let the cover reach the compositor. Selection already works.
            try? await Task.sleep(for:.milliseconds(24))
            let result = await RetinaCapture.attempt(pid:source.pid,id:source.id,frame:source.frame,on:screenID,
                                                      preferences:source.preferences,preview:canvas.original) { [weak self] in
                self?.coversSource == true && self?.isKeyWindow == true
            }
            preparation = nil
            if case .restoreFailed = result { restoreFailed = true }
            if Task.isCancelled || restoreFailed { close(); return }
            if case .captured(let image) = result, canvas.adoptRetina(image,factor:limit) {
                bar.offer(choices)
            } else { bar.showDensity("1×") }
            if let text = pendingAccept {
                pendingAccept = nil
                accept(text:text)
            }
        }
    }

    override func close() {
        if let preparation {
            pendingAccept = nil
            preparation.cancel()
            return
        }
        super.close()
    }

    func windowDidResignKey(_ notification:Notification) {
        // A Space or application switch invalidates the cover.
        preparation?.cancel()
    }

    override func sendEvent(_ event:NSEvent) {
        // A quick mouse-up can precede the high-resolution frame. Freeze
        // that exact selection while the window returns, but always allow Esc.
        if pendingAccept != nil {
            if event.type == .keyDown, event.keyCode == 53 { close() }
            return
        }
        super.sendEvent(event)
    }

    override func performClose(_ sender: Any?) { close() }
    override func cancelOperation(_ sender: Any?) { close() }
    func windowWillClose(_ notification: Notification) {
        contentView = nil
        // Bundled artwork is immutable. Keep the bounded cache warm between captures.
        if IconPack.editorStyle == IconPack.custom.id { ShareIcons.clearCache() }
        completion?(nil)
        completion = nil
    }

    private func accept(text: Bool = false) {
        guard text ? canvas.hasCrop : canvas.canExport else { NSSound.beep(); return }
        if preparation != nil { pendingAccept = text; return }
        do {
            let output = try canvas.renderExport(percent:100,filter:exportFilter)
            remainingScale = output.remainingScale
            textOnly = textOnly || text
            if !textOnly, let display {
                if let box = canvas.selectedRegion, canvas.marks.contains(where: { $0.tool == .regionRectangle }) {
                    Self.previous = (display, dimensions.width, dimensions.height, box)
                } else { Self.previous = nil }
            }
            completion?(output.image)
            completion = nil
            close()
        } catch { presentError(error) }
    }
}
