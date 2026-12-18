import AppKit
import ApplicationServices
import ScreenCaptureKit
import OSLog

// Keep Accessibility IPC off the editor's event loop. Never identify a window
// by title or position alone. Move only standard windows and leave focus alone.
private actor WindowPosition {
    private let element: AXUIElement
    let original: CGRect
    let id: CGWindowID

    private init(_ element: AXUIElement, id: CGWindowID, frame: CGRect) {
        self.element = element
        self.id = id
        original = frame
    }

    private static func read(_ element: AXUIElement, _ key: String) -> CFTypeRef? {
        var value: CFTypeRef?
        guard AXUIElementCopyAttributeValue(element,key as CFString,&value) == .success else { return nil }
        return value
    }

    nonisolated static func find(pid: pid_t, id: CGWindowID, frame: CGRect) async -> WindowPosition? {
        guard AXIsProcessTrusted(), pid > 0, id != 0 else { return nil }
        let app = AXUIElementCreateApplication(pid)
        AXUIElementSetMessagingTimeout(app,0.09)
        guard let windows = read(app,kAXWindowsAttribute) as? [AXUIElement],
              let element = windows.first(where:{ syAXWindowID($0) == id }) else { return nil }
        AXUIElementSetMessagingTimeout(element,0.09)
        var movable = DarwinBoolean(false)
        guard read(element,kAXSubroleAttribute) as? String == kAXStandardWindowSubrole,
              read(element,kAXMinimizedAttribute) as? Bool == false,
              read(element,"AXFullScreen") as? Bool != true,
              (read(element,"AXSheets") as? [AXUIElement] ?? []).isEmpty,
              AXUIElementIsAttributeSettable(element,kAXPositionAttribute as CFString,&movable) == .success,
              movable.boolValue else { return nil }
        return WindowPosition(element,id:id,frame:frame)
    }

    private func frame() -> CGRect? {
        guard syAXWindowID(element) == id,
              let position = Self.read(element,kAXPositionAttribute), CFGetTypeID(position) == AXValueGetTypeID(),
              let dimensions = Self.read(element,kAXSizeAttribute), CFGetTypeID(dimensions) == AXValueGetTypeID() else { return nil }
        var point = CGPoint.zero, size = CGSize.zero
        guard AXValueGetValue(position as! AXValue,.cgPoint,&point),
              AXValueGetValue(dimensions as! AXValue,.cgSize,&size) else { return nil }
        return CGRect(origin:point,size:size)
    }

    func unchanged() -> Bool { frame() == original }

    private func write(_ point: CGPoint) -> Bool {
        var p = point
        guard let value = AXValueCreate(.cgPoint,&p) else { return false }
        return AXUIElementSetAttributeValue(element,kAXPositionAttribute as CFString,value) == .success
    }

    func visit(_ destination: CGPoint) -> Bool? {
        guard !Task.isCancelled, unchanged() else { return nil }
        return write(destination)
    }

    func restore() -> Bool {
        // A timed-out write might still have reached the other process.
        for _ in 0..<2 {
            _ = write(original.origin)
            // Some apps constrain their frame when the display changes.
            // Restore only if that happened, after returning to the source.
            if let current = frame(), current.size != original.size, current.origin == original.origin {
                var size = original.size
                if let value = AXValueCreate(.cgSize,&size) {
                    AXUIElementSetAttributeValue(element,kAXSizeAttribute as CFString,value)
                }
            }
            if unchanged() { return true }
        }
        return false
    }
}

@MainActor
enum RetinaCapture {
    private static let log = Logger(subsystem:"com.bodring.sharey.mac",category:"Retina")
    enum Result { case captured(CGImage), unavailable, restoreFailed }
    static func choices(on screen: NSScreen) -> [CGFloat] {
        guard let id = ScreenCapture.displayID(for:screen), CGDisplayIsInMirrorSet(id) == 0 else { return [1] }
        let density = screen.backingScaleFactor
        return RetinaScale.choices(pixels:RetinaScale.size(screen.frame.size,at:density), backing:density)
    }

    static func eligibleScreen(for frame: CGRect) -> NSScreen? {
        guard displaySize(for:frame.size) != nil else { return nil }
        return NSScreen.screens.first { screen in
            guard let id = ScreenCapture.displayID(for:screen) else { return false }
            return CGDisplayBounds(id).contains(frame) && choices(on:screen).count > 1
        }
    }

    static var available: Bool { NSScreen.screens.contains { choices(on:$0).count > 1 } }

    static func offered(for pid:pid_t?) -> Bool {
        guard available else { return false }
        // On mixed desktops the menu bar can be on a different screen from the app.
        guard NSScreen.screens.count > 1, let pid else { return true }
        let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly,.excludeDesktopElements],
                                              kCGNullWindowID) as? [[String:Any]]
        guard let item = list?.first(where:{
            ($0[kCGWindowOwnerPID as String] as? NSNumber)?.int32Value == pid &&
            $0[kCGWindowLayer as String] as? Int == 0
        }), let bounds = item[kCGWindowBounds as String] as? NSDictionary,
              let frame = CGRect(dictionaryRepresentation:bounds) else { return false }
        return eligibleScreen(for:frame) != nil
    }
    struct Source {
        let pid: pid_t
        let id: CGWindowID
        let frame: CGRect
        let scale: Float
        let preferences: Preferences

        func density(width: Int, height: Int) -> Int? {
            guard scale == 1 || scale == 2, frame.width * CGFloat(scale) == CGFloat(width),
                  frame.height * CGFloat(scale) == CGFloat(height) else { return nil }
            return Int(scale)
        }
    }

    static func displaySize(for size: CGSize) -> CGSize? {
        // Allow for the menu bar, Dock and window placement constraints.
        guard size.width >= 1, size.height >= 1, size.width <= 3968, size.height <= 3952,
              size.width*size.height <= 9_000_000 else { return nil }
        return CGSize(width:max(1280,ceil((size.width+128)/16)*16),
                      height:max(800,ceil((size.height+144)/16)*16))
    }

    static func matches(_ frame: CGRect, original: CGRect, display: CGRect, scale: Float) -> Bool {
        scale == 2 && !frame.isEmpty && frame.size == original.size && display.contains(frame)
    }

    // The first frame after a display change can be blank, padded, or show a
    // different layout. A small comparison allows text antialiasing to change.
    nonisolated static func compatible(_ preview: CGImage, _ candidate: CGImage) -> Bool {
        guard candidate.width == preview.width*2, candidate.height == preview.height*2 else { return false }
        let width = 48, height = 32
        func sample(_ image: CGImage) -> [UInt8]? {
            guard let context = CGContext(data:nil,width:width,height:height,bitsPerComponent:8,bytesPerRow:width*4,
                                          space:CGColorSpace(name:CGColorSpace.sRGB)!,
                                          bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue),
                  let pixels = context.data?.assumingMemoryBound(to:UInt8.self) else { return nil }
            context.interpolationQuality = .medium
            context.draw(image,in:CGRect(x:0,y:0,width:width,height:height))
            return withExtendedLifetime(context) { Array(UnsafeBufferPointer(start:pixels,count:width*height*4)) }
        }
        guard let a = sample(preview), let b = sample(candidate) else { return false }
        var mismatch = 0, opaque = 0
        for i in stride(from:0,to:b.count,by:4) {
            if b[i+3] > 16 { opaque += 1 }
            if (0..<4).contains(where:{ abs(Int(a[i+$0])-Int(b[i+$0])) > 48 }) { mismatch += 1 }
        }
        return opaque > 0 && mismatch * 10 < width * height
    }

    // Limit time spent away from the desktop even if ScreenCaptureKit stalls.
    // Late results can only resolve this isolated request, never move a window.
    @MainActor private final class Request {
        var continuation: CheckedContinuation<CGImage?,Never>?
        func finish(_ image: CGImage?) {
            continuation?.resume(returning:image)
            continuation = nil
        }
    }

    private static func capture(id: CGWindowID, pid: pid_t, original: CGRect, display: CGRect,
                                preferences: Preferences, preview:CGImage) async -> CGImage? {
        let request = Request()
        let worker = Task {
            defer { request.finish(nil) }
            for delay in [16,16,24,32,48,64] {
                try await Task.sleep(for:.milliseconds(delay))
                let content = try await SCShareableContent.excludingDesktopWindows(true,onScreenWindowsOnly:true)
                guard !Task.isCancelled else { return }
                guard let window = content.windows.first(where:{ $0.windowID == id && $0.owningApplication?.processID == pid })
                else { continue }
                let filter = SCContentFilter(desktopIndependentWindow:window)
                guard matches(window.frame,original:original,display:display,scale:filter.pointPixelScale),
                      filter.contentRect.size == original.size else { continue }
                let image = try await ScreenCapture.screenshot(filter:filter,preferences:preferences,nativeOnly:true)
                guard !Task.isCancelled else { return }
                if await Task.detached(priority:.userInitiated,operation:{ compatible(preview,image) }).value {
                    request.finish(image)
                    return
                }
            }
        }
        let timer = Task {
            try await Task.sleep(for:.milliseconds(380))
            request.finish(nil)
        }
        defer { worker.cancel(); timer.cancel() }
        return await withTaskCancellationHandler {
            await withCheckedContinuation { request.continuation = $0 }
        } onCancel: {
            Task { @MainActor in request.finish(nil) }
        }
    }

    // Create and tear down the display away from the main actor. The handle
    // never crosses actor boundaries or outlives this command.
    nonisolated private static func withDisplay(size:CGSize,
        visit: @MainActor @Sendable (CGDirectDisplayID) async -> (CGImage?,Bool)?
    ) async -> (CGImage?,Bool)? {
        var id: CGDirectDisplayID = 0
        guard !Task.isCancelled, let handle = syOpenRetinaScreen(UInt32(size.width),UInt32(size.height),&id)
        else { return nil }
        defer { syCloseRetinaScreen(handle) }
        return await visit(id)
    }

    static func attempt(pid: pid_t, id: CGWindowID, frame: CGRect, on screenID: CGDirectDisplayID,
                        preferences: Preferences, preview:CGImage, covered: @escaping @MainActor () -> Bool) async -> Result {
        let start = ContinuousClock.now
        let bounds = CGDisplayBounds(screenID)
        let main = CGMainDisplayID()
        let displays = NSScreen.screens.compactMap { ScreenCapture.displayID(for:$0) }.map { ($0,CGDisplayBounds($0)) }
        guard !Task.isCancelled, covered(), CGDisplayIsInMirrorSet(screenID) == 0,
              bounds.contains(frame), frame == frame.integral, let size = displaySize(for:frame.size),
              let target = await WindowPosition.find(pid:pid,id:id,frame:frame),
              await target.unchanged(), !Task.isCancelled, covered() else { return .unavailable }

        let outcome = await withDisplay(size:size) { virtualID in
            func destination() -> CGRect? {
                guard CGDisplayIsActive(virtualID) != 0, CGDisplayIsInMirrorSet(virtualID) == 0,
                      CGMainDisplayID() == main, displays.allSatisfy({ CGDisplayBounds($0.0) == $0.1 }),
                      let mode = CGDisplayCopyDisplayMode(virtualID),
                      mode.pixelWidth == 2 * mode.width, mode.pixelHeight == 2 * mode.height,
                      NSScreen.screens.count == displays.count + 1,
                      let screen = NSScreen.screens.first(where:{ ScreenCapture.displayID(for:$0) == virtualID })
                else { return nil }
                let display = CGDisplayBounds(virtualID)
                let work = screen.visibleFrame
                let safe = CGRect(x:display.minX + work.minX - screen.frame.minX,
                                  y:display.minY + screen.frame.maxY - work.maxY, width:work.width,height:work.height)
                guard display.size == size, displays.allSatisfy({ !display.intersects($0.1) }), safe.width >= frame.width,
                      safe.height >= frame.height else { return nil }
                return safe
            }
            while destination() == nil {
                guard !Task.isCancelled, start.duration(to:.now) < .milliseconds(550) else { return nil }
                try? await Task.sleep(for:.milliseconds(12))
            }
            guard let safe = destination(), covered(), !Task.isCancelled else { return nil }
            let point = CGPoint(x:floor(safe.midX-frame.width/2),y:floor(safe.midY-frame.height/2))
            // Do not throw or return between the first position write and restore.
            guard let moved = await target.visit(point) else { return nil }
            var result: CGImage?
            if moved && !Task.isCancelled && covered() {
                result = await capture(id:id,pid:pid,original:frame,display:CGDisplayBounds(virtualID),
                                       preferences:preferences,preview:preview)
            }
            return (result,await target.restore())
        }
        guard let (result,restored) = outcome else { return .unavailable }
        // Keep the editor opaque through the compositor's return frame, even
        // if Escape cancelled the capture.
        await Task.detached { try? await Task.sleep(for:.milliseconds(34)) }.value
        let verified = await target.unchanged()
        if !restored || !verified {
            guard await target.restore() else {
                log.error("Could not verify original window frame after Retina capture")
                return .restoreFailed
            }
        }
        log.notice("Retina capture completed in \(String(describing:start.duration(to:.now)),privacy:.public), 2x: \(result != nil)")
        return result.map(Result.captured) ?? .unavailable
    }
}
